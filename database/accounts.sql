-- Аккаунты, сеансы и права. Выполнить после lectures.sql и quiz.sql от владельца курса.
-- Технические роли не получают паролей из проекта. Задайте их отдельно.
BEGIN;
SET LOCAL client_encoding = 'UTF8';
-- База выделена приложению: только владелец создаёт объекты в общей схеме.
REVOKE CREATE ON SCHEMA public FROM PUBLIC;
CREATE EXTENSION IF NOT EXISTS pgcrypto WITH SCHEMA public;
DO $roles$
BEGIN
    IF NOT EXISTS (SELECT FROM pg_roles WHERE rolname = 'cryptolearn_reader') THEN
        CREATE ROLE cryptolearn_reader LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOBYPASSRLS;
    END IF;
    IF NOT EXISTS (SELECT FROM pg_roles WHERE rolname = 'cryptolearn_editor') THEN
        CREATE ROLE cryptolearn_editor LOGIN NOSUPERUSER NOCREATEDB NOCREATEROLE NOBYPASSRLS;
    END IF;
    IF EXISTS (SELECT FROM pg_roles WHERE rolname IN ('cryptolearn_reader','cryptolearn_editor')
               AND (rolsuper OR rolcreatedb OR rolcreaterole OR rolbypassrls))
       OR pg_has_role('cryptolearn_reader', 'cryptolearn_editor', 'MEMBER') THEN
        RAISE EXCEPTION 'Проверьте полномочия технических ролей: у них слишком много прав';
    END IF;
END;
$roles$;

-- Закрытые таблицы и отдельно доступные клиенту функции.
CREATE SCHEMA IF NOT EXISTS cryptolearn_private;
CREATE SCHEMA IF NOT EXISTS cryptolearn_api;
REVOKE ALL ON SCHEMA cryptolearn_private, cryptolearn_api FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
REVOKE CREATE ON SCHEMA public, cryptolearn FROM cryptolearn_reader, cryptolearn_editor;
GRANT USAGE ON SCHEMA cryptolearn_api, cryptolearn TO cryptolearn_reader, cryptolearn_editor;

CREATE TABLE IF NOT EXISTS cryptolearn_private.accounts (
    account_id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    login_name text NOT NULL CHECK (login_name COLLATE "C" ~ '^[A-Za-z0-9_]{3,20}$'),
    is_administrator boolean NOT NULL DEFAULT false,
    registered_at timestamptz NOT NULL DEFAULT current_timestamp,
    last_sign_in_at timestamptz,
    sign_in_count bigint NOT NULL DEFAULT 0 CHECK (sign_in_count >= 0)
);
CREATE UNIQUE INDEX IF NOT EXISTS unique_login_name ON cryptolearn_private.accounts (lower(login_name COLLATE "C"));
-- Один первоначальный администратор на курс, в том числе при одновременной регистрации.
CREATE UNIQUE INDEX IF NOT EXISTS one_administrator ON cryptolearn_private.accounts (is_administrator) WHERE is_administrator;

CREATE TABLE IF NOT EXISTS cryptolearn_private.credentials (
    account_id bigint PRIMARY KEY REFERENCES cryptolearn_private.accounts ON DELETE CASCADE,
    password_salt bytea NOT NULL CHECK (octet_length(password_salt) = 16),
    password_check bytea NOT NULL CHECK (octet_length(password_check) = 32)
);
CREATE UNIQUE INDEX IF NOT EXISTS unique_password_salt ON cryptolearn_private.credentials(password_salt);
-- Старые проверочные значения нельзя принять за SHA-256. Профили и история остаются.
ALTER TABLE cryptolearn_private.credentials ADD COLUMN IF NOT EXISTS uses_sha256 boolean NOT NULL DEFAULT false;
ALTER TABLE cryptolearn_private.credentials ALTER COLUMN uses_sha256 SET DEFAULT true;

CREATE TABLE IF NOT EXISTS cryptolearn_private.login_sessions (
    token_hash bytea PRIMARY KEY CHECK (octet_length(token_hash) = 32),
    account_id bigint NOT NULL REFERENCES cryptolearn_private.accounts ON DELETE CASCADE,
    database_login name NOT NULL,
    remember_sign_in boolean NOT NULL,
    expires_at timestamptz NOT NULL
);
CREATE INDEX IF NOT EXISTS session_expiration ON cryptolearn_private.login_sessions (expires_at);

-- После обновления старая программа не должна писать хеши прежнего формата.
DROP FUNCTION IF EXISTS cryptolearn_api.create_account(text, text, text, boolean);
DROP FUNCTION IF EXISTS cryptolearn_api.sign_in(text, text, boolean, boolean);
DROP FUNCTION IF EXISTS cryptolearn_private.seal_password(bytea, text);
DELETE FROM cryptolearn_private.login_sessions
WHERE account_id IN (SELECT account_id FROM cryptolearn_private.credentials WHERE NOT uses_sha256);

CREATE OR REPLACE FUNCTION cryptolearn_api.can_create_administrator()
RETURNS boolean LANGUAGE sql SECURITY DEFINER STABLE SET search_path = pg_catalog, pg_temp AS $$
    SELECT (pg_has_role(session_user, 'cryptolearn_editor', 'USAGE')
            AND NOT EXISTS (SELECT FROM cryptolearn_private.accounts WHERE is_administrator))
       OR (session_user = current_user AND EXISTS (
           SELECT FROM cryptolearn_private.accounts a JOIN cryptolearn_private.credentials c USING (account_id)
           WHERE a.is_administrator AND NOT c.uses_sha256))
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.register_sha256(
    requested_login text, salt_hex text, password_hash text, administrator boolean)
RETURNS text LANGUAGE plpgsql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
DECLARE
    new_account bigint;
BEGIN
    IF requested_login COLLATE "C" !~ '^[A-Za-z0-9_]{3,20}$' OR salt_hex !~ '^[0-9a-f]{32}$'
       OR password_hash !~ '^[0-9a-f]{64}$' THEN RETURN 'invalid'; END IF;
    -- Только владелец функции при разовом переносе старого профиля.
    -- Обычная регистрация никогда не заменяет чужой пароль.
    IF session_user = current_user THEN
        UPDATE cryptolearn_private.credentials c
           SET password_salt = decode(salt_hex, 'hex'), password_check = decode(password_hash, 'hex'), uses_sha256 = true
          FROM cryptolearn_private.accounts a
         WHERE a.account_id = c.account_id AND NOT c.uses_sha256 AND a.is_administrator = administrator
           AND lower(a.login_name COLLATE "C") = lower(requested_login COLLATE "C");
        IF FOUND THEN RETURN 'ok'; END IF;
    END IF;
    IF administrator AND NOT cryptolearn_api.can_create_administrator() THEN RETURN 'forbidden'; END IF;
    IF NOT administrator AND lower(requested_login COLLATE "C") = 'admin' THEN RETURN 'reserved'; END IF;
    INSERT INTO cryptolearn_private.accounts(login_name, is_administrator)
    VALUES (requested_login, administrator) ON CONFLICT DO NOTHING RETURNING account_id INTO new_account;
    IF NOT FOUND THEN RETURN 'duplicate'; END IF;
    INSERT INTO cryptolearn_private.credentials(account_id, password_salt, password_check)
    VALUES (new_account, decode(salt_hex, 'hex'), decode(password_hash, 'hex'));
    RETURN 'ok';
END;
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.login_salt(requested_login text)
RETURNS text LANGUAGE sql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
    SELECT encode(coalesce(
        (SELECT c.password_salt FROM cryptolearn_private.accounts a
         JOIN cryptolearn_private.credentials c USING (account_id)
         WHERE lower(a.login_name COLLATE "C") = lower(requested_login COLLATE "C")),
        public.gen_random_bytes(16)), 'hex')
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.sign_in_sha256(
    requested_login text, password_hash text, administrator boolean, remember boolean)
RETURNS TABLE(display_name text, session_key text)
LANGUAGE plpgsql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
DECLARE
    profile record;
    ticket text;
BEGIN
    IF password_hash !~ '^[0-9a-f]{64}$' OR (administrator AND
       (remember OR NOT pg_has_role(session_user, 'cryptolearn_editor', 'USAGE'))) THEN RETURN; END IF;
    SELECT a.account_id, a.login_name INTO profile
    FROM cryptolearn_private.accounts a JOIN cryptolearn_private.credentials c USING (account_id)
    WHERE lower(a.login_name COLLATE "C") = lower(requested_login COLLATE "C")
      AND a.is_administrator = administrator AND c.uses_sha256
      AND c.password_check = decode(password_hash, 'hex');
    IF NOT FOUND THEN RETURN; END IF;
    UPDATE cryptolearn_private.accounts SET last_sign_in_at = current_timestamp, sign_in_count = sign_in_count + 1
        WHERE account_id = profile.account_id;
    DELETE FROM cryptolearn_private.login_sessions WHERE expires_at <= current_timestamp;
    ticket := encode(public.gen_random_bytes(32), 'hex');
    INSERT INTO cryptolearn_private.login_sessions(token_hash, account_id, database_login, remember_sign_in, expires_at)
    VALUES (public.digest(ticket, 'sha256'), profile.account_id, session_user, remember,
            current_timestamp + CASE WHEN remember THEN interval '14 days' ELSE interval '8 hours' END);
    RETURN QUERY SELECT profile.login_name, ticket;
END;
$$;

-- Сеанс привязан к роли подключения PostgreSQL. Имя пользователя от клиента не заменяет проверку сеанса.
CREATE OR REPLACE FUNCTION cryptolearn_private.actor(ticket text)
RETURNS SETOF cryptolearn_private.accounts LANGUAGE sql STABLE STRICT SET search_path = pg_catalog, pg_temp AS $$
    SELECT a.* FROM cryptolearn_private.login_sessions s JOIN cryptolearn_private.accounts a USING (account_id)
    WHERE s.token_hash = public.digest(ticket, 'sha256') AND s.expires_at > current_timestamp
      AND s.database_login = session_user
      AND (NOT a.is_administrator OR pg_has_role(session_user, 'cryptolearn_editor', 'USAGE'))
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.remembered_student(ticket text)
RETURNS text LANGUAGE sql SECURITY DEFINER STABLE STRICT SET search_path = pg_catalog, pg_temp AS $$
    SELECT a.login_name FROM cryptolearn_private.actor(ticket) a
    JOIN cryptolearn_private.login_sessions s USING (account_id)
    WHERE s.token_hash = public.digest(ticket, 'sha256') AND s.remember_sign_in AND NOT a.is_administrator
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.sign_out(ticket text)
RETURNS void LANGUAGE sql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
    DELETE FROM cryptolearn_private.login_sessions
    WHERE token_hash = public.digest(ticket, 'sha256') AND database_login = session_user
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.account_names(ticket text)
RETURNS SETOF text LANGUAGE sql SECURITY DEFINER STABLE STRICT SET search_path = pg_catalog, pg_temp AS $$
    SELECT login_name FROM cryptolearn_private.accounts
    WHERE EXISTS (SELECT FROM cryptolearn_private.actor(ticket) WHERE is_administrator)
    ORDER BY is_administrator, lower(login_name COLLATE "C")
$$;

-- Для редактора недостаточно выбрать режим в окне. Проверяем серверный сеанс в той же транзакции.
CREATE OR REPLACE FUNCTION cryptolearn_api.may_edit_course()
RETURNS boolean LANGUAGE sql SECURITY DEFINER STABLE SET search_path = pg_catalog, pg_temp AS $$
    SELECT EXISTS (SELECT FROM cryptolearn_private.actor(current_setting('cryptolearn.session_key', true))
                   WHERE is_administrator)
$$;

REVOKE ALL ON ALL TABLES IN SCHEMA cryptolearn_private FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
REVOKE ALL ON ALL SEQUENCES IN SCHEMA cryptolearn_private FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA cryptolearn_private FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
REVOKE ALL ON ALL FUNCTIONS IN SCHEMA cryptolearn_api FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
GRANT EXECUTE ON ALL FUNCTIONS IN SCHEMA cryptolearn_api TO cryptolearn_reader, cryptolearn_editor;
REVOKE EXECUTE ON FUNCTION cryptolearn_api.account_names(text) FROM cryptolearn_reader;

REVOKE ALL ON ALL TABLES IN SCHEMA cryptolearn FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
GRANT SELECT ON cryptolearn.topics, cryptolearn.subtopics, cryptolearn.materials, cryptolearn.quiz_questions
    TO cryptolearn_reader, cryptolearn_editor;
-- Не потерять доступ к банку при повторной настройке прав после trainer.sql.
DO $trainer_grant$
BEGIN
    IF to_regclass('cryptolearn.trainer_questions') IS NOT NULL THEN
        GRANT SELECT ON cryptolearn.trainer_questions TO cryptolearn_reader, cryptolearn_editor;
    END IF;
END;
$trainer_grant$;
GRANT INSERT, UPDATE (title, revision) ON cryptolearn.topics TO cryptolearn_editor;
GRANT INSERT, DELETE ON cryptolearn.subtopics TO cryptolearn_editor;
GRANT INSERT ON cryptolearn.materials TO cryptolearn_editor;

-- Ограничения строк действуют и вне Qt. Владелец таблиц может проводить миграции.
ALTER TABLE cryptolearn.topics ENABLE ROW LEVEL SECURITY;
ALTER TABLE cryptolearn.subtopics ENABLE ROW LEVEL SECURITY;
ALTER TABLE cryptolearn.materials ENABLE ROW LEVEL SECURITY;
DROP POLICY IF EXISTS read_topics ON cryptolearn.topics;
DROP POLICY IF EXISTS read_sections ON cryptolearn.subtopics;
DROP POLICY IF EXISTS read_materials ON cryptolearn.materials;
DROP POLICY IF EXISTS edit_topics ON cryptolearn.topics;
DROP POLICY IF EXISTS edit_sections ON cryptolearn.subtopics;
DROP POLICY IF EXISTS edit_materials ON cryptolearn.materials;
CREATE POLICY read_topics ON cryptolearn.topics FOR SELECT TO cryptolearn_reader, cryptolearn_editor USING (true);
CREATE POLICY read_sections ON cryptolearn.subtopics FOR SELECT TO cryptolearn_reader, cryptolearn_editor USING (true);
CREATE POLICY read_materials ON cryptolearn.materials FOR SELECT TO cryptolearn_reader, cryptolearn_editor USING (true);
CREATE POLICY edit_topics ON cryptolearn.topics FOR ALL TO cryptolearn_editor
    USING ((SELECT cryptolearn_api.may_edit_course())) WITH CHECK ((SELECT cryptolearn_api.may_edit_course()));
CREATE POLICY edit_sections ON cryptolearn.subtopics FOR ALL TO cryptolearn_editor
    USING ((SELECT cryptolearn_api.may_edit_course())) WITH CHECK ((SELECT cryptolearn_api.may_edit_course()));
CREATE POLICY edit_materials ON cryptolearn.materials FOR ALL TO cryptolearn_editor
    USING ((SELECT cryptolearn_api.may_edit_course())) WITH CHECK ((SELECT cryptolearn_api.may_edit_course()));
COMMIT;
