-- Статистика и проверка результатов итогового теста. Выполнить после accounts.sql.
BEGIN;
SET LOCAL client_encoding = 'UTF8';

CREATE TABLE IF NOT EXISTS cryptolearn_private.study_activity (
    account_id bigint NOT NULL REFERENCES cryptolearn_private.accounts ON DELETE CASCADE,
    activity_name text NOT NULL CHECK (activity_name IN ('lectures','euclid','vigenere','caesar','affine','analysis')),
    total_count bigint NOT NULL DEFAULT 1 CHECK (total_count > 0),
    PRIMARY KEY (account_id, activity_name)
);
CREATE TABLE IF NOT EXISTS cryptolearn_private.quiz_attempts (
    attempt_id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    account_id bigint NOT NULL REFERENCES cryptolearn_private.accounts ON DELETE CASCADE,
    topic_id text REFERENCES cryptolearn.topics(id) ON DELETE SET NULL,
    topic_title text NOT NULL,
    correct_answers integer NOT NULL CHECK (correct_answers >= 0),
    total_questions integer NOT NULL CHECK (total_questions > 0 AND total_questions >= correct_answers),
    completed_at timestamptz NOT NULL DEFAULT current_timestamp
);
CREATE INDEX IF NOT EXISTS attempts_by_student ON cryptolearn_private.quiz_attempts(account_id, completed_at DESC);

CREATE OR REPLACE FUNCTION cryptolearn_api.record_activity(ticket text, activity text)
RETURNS boolean LANGUAGE plpgsql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
BEGIN
    INSERT INTO cryptolearn_private.study_activity AS counters (account_id, activity_name)
        SELECT account_id, activity FROM cryptolearn_private.actor(ticket) WHERE NOT is_administrator
        ON CONFLICT (account_id, activity_name) DO UPDATE SET total_count = counters.total_count + 1;
    RETURN FOUND;
END;
$$;

-- Сервер заново считает балл и отвергает неполную попытку. Тексты ответов не записываются.
CREATE OR REPLACE FUNCTION cryptolearn_api.finish_quiz(ticket text, topic text, answers integer[], shown_score integer)
RETURNS boolean LANGUAGE plpgsql SECURITY DEFINER STRICT SET search_path = pg_catalog, pg_temp AS $$
DECLARE
    student bigint;
    expected integer[];
    points integer := 0;
BEGIN
    SELECT account_id INTO student FROM cryptolearn_private.actor(ticket) WHERE NOT is_administrator;
    IF NOT FOUND THEN RETURN false; END IF;
    SELECT array_agg(correct_choice ORDER BY position) INTO expected FROM cryptolearn.quiz_questions WHERE topic_id = topic;
    IF expected IS NULL OR array_ndims(answers) <> 1 OR array_lower(answers, 1) <> 1
       OR cardinality(answers) <> cardinality(expected) THEN RETURN false; END IF;
    FOR i IN 1..cardinality(expected) LOOP
        IF answers[i] IS NULL OR answers[i] NOT BETWEEN 1 AND 3 THEN RETURN false; END IF;
        IF answers[i] = expected[i] THEN points := points + 1; END IF;
    END LOOP;
    IF points <> shown_score THEN RETURN false; END IF;
    INSERT INTO cryptolearn_private.quiz_attempts (account_id, topic_id, topic_title, correct_answers, total_questions)
        SELECT student, id, title, points, cardinality(expected) FROM cryptolearn.topics WHERE id = topic;
    RETURN FOUND;
END;
$$;

CREATE OR REPLACE FUNCTION cryptolearn_api.statistics(ticket text, requested_login text)
RETURNS TABLE(display_name text, admin_mode boolean, registration_date timestamptz, last_sign_in timestamptz,
              sign_ins bigint, activity_counts jsonb, attempt_date timestamptz, quiz_title text, correct integer, total integer)
LANGUAGE sql SECURITY DEFINER STABLE STRICT SET search_path = pg_catalog, pg_temp AS $$
    SELECT a.login_name, a.is_administrator, a.registered_at, a.last_sign_in_at, a.sign_in_count,
           (SELECT jsonb_object_agg(c.activity_name, c.total_count) FROM cryptolearn_private.study_activity c
            WHERE c.account_id = a.account_id),
           q.completed_at, q.topic_title, q.correct_answers, q.total_questions
    FROM cryptolearn_private.actor(ticket) viewer
    JOIN cryptolearn_private.accounts a ON (a.account_id = viewer.account_id OR viewer.is_administrator)
    LEFT JOIN cryptolearn_private.quiz_attempts q ON q.account_id = a.account_id
    WHERE lower(a.login_name COLLATE "C") = lower(requested_login COLLATE "C")
    ORDER BY q.completed_at DESC, q.attempt_id DESC
$$;

-- Программе нужны только функции, а не прямой доступ к учебной истории.
REVOKE ALL ON cryptolearn_private.study_activity, cryptolearn_private.quiz_attempts
    FROM PUBLIC, cryptolearn_reader, cryptolearn_editor;
REVOKE ALL ON FUNCTION cryptolearn_api.record_activity(text, text),
    cryptolearn_api.finish_quiz(text, text, integer[], integer), cryptolearn_api.statistics(text, text) FROM PUBLIC;
GRANT EXECUTE ON FUNCTION cryptolearn_api.record_activity(text, text),
    cryptolearn_api.finish_quiz(text, text, integer[], integer), cryptolearn_api.statistics(text, text)
    TO cryptolearn_reader, cryptolearn_editor;
COMMIT;
