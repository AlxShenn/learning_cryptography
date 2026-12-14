-- Итоговый тест. Выполнить после lectures.sql.
BEGIN;
SET LOCAL client_encoding = 'UTF8';

DO $quiz$
DECLARE
    new_quiz boolean := to_regclass('cryptolearn.quiz_questions') IS NULL;
    question_no integer;
BEGIN
    CREATE TABLE IF NOT EXISTS cryptolearn.quiz_questions (
        topic_id text NOT NULL REFERENCES cryptolearn.topics(id) ON DELETE CASCADE,
        position integer NOT NULL CHECK (position > 0),
        prompt text NOT NULL CHECK (btrim(prompt) <> ''),
        choices text[] NOT NULL CHECK (array_ndims(choices) = 1 AND array_lower(choices, 1) = 1
            AND cardinality(choices) = 3 AND array_position(choices, NULL) IS NULL),
        correct_choice integer NOT NULL CHECK (correct_choice BETWEEN 1 AND 3),
        explanation text NOT NULL CHECK (btrim(explanation) <> ''),
        PRIMARY KEY (topic_id, position)
    );

    INSERT INTO cryptolearn.migrations (version) VALUES (2) ON CONFLICT DO NOTHING;
    IF NOT FOUND THEN RETURN; END IF;
    IF NOT EXISTS (SELECT FROM cryptolearn.topics WHERE id = 'course:summary' AND is_course) THEN
        RETURN;
    END IF;

    -- В старом курсе первые шесть вопросов уже были. Не заменяем их и правки преподавателя.
    IF new_quiz THEN
        INSERT INTO cryptolearn.quiz_questions (topic_id, position, prompt, choices, correct_choice, explanation) VALUES
            ('course:summary', 1, 'Какое свойство позволяет обнаружить изменение сообщения?', ARRAY['Конфиденциальность', 'Целостность', 'Аутентичность'], 2, 'Целостность означает, что изменение данных можно обнаружить.'),
            ('course:summary', 2, 'Какой элемент нейтрален в группе целых чисел по сложению?', ARRAY['0', '1', '−1'], 1, 'Нуль: для любого целого a выполняется a + 0 = 0 + a = a.'),
            ('course:summary', 3, 'Сколько чисел от 1 до 15 взаимно просты с 15?', ARRAY['4', '6', '8'], 3, '15 = 3 · 5, поэтому φ(15) = (3 − 1) · (5 − 1) = 8.'),
            ('course:summary', 4, 'Какое число обратно к 7 по модулю 26?', ARRAY['19', '15', '11'], 2, '7 · 15 = 105 = 4 · 26 + 1. Остаток равен единице.'),
            ('course:summary', 5, 'Что получают участники в результате протокола Диффи — Хеллмана?', ARRAY['Общий секрет', 'Подписанный документ', 'Сертификат'], 1, 'Участники согласуют общий секрет. Шифрование сообщений — отдельная операция.'),
            ('course:summary', 6, 'Что называют коллизией хэш-функции?', ARRAY['Изменение хэша файла', 'Повторный расчёт хэша', 'Одинаковый хэш разных данных'], 3, 'Для коллизии нужны разные входы x и y, для которых H(x) = H(y).');
    END IF;

    SELECT coalesce(max(position), 0) INTO question_no
    FROM cryptolearn.quiz_questions WHERE topic_id = 'course:summary';
    INSERT INTO cryptolearn.quiz_questions (topic_id, position, prompt, choices, correct_choice, explanation) VALUES
        ('course:summary',question_no+1,'Куда перейдёт Y при сдвиге Цезаря на 3?',ARRAY['B','A','Z'],1,'Y имеет номер 24. Остаток от 24 + 3 по модулю 26 равен 1. Это B.'),
        ('course:summary',question_no+2,'Какой шифротекст даст A!A с ключом BC в учебном шифре Виженера?',ARRAY['B!B','B!C','C!B'],2,'Восклицательный знак не расходует букву ключа. Сдвиги равны 1 и 2.'),
        ('course:summary',question_no+3,'Зачем нужен тег аутентификации в AES-GCM?',ARRAY['Удлинить ключ','Сжать данные','Проверить подлинность данных'],3,'Тег проверяется с ключом. При неудачной проверке сообщение не принимают.'),
        ('course:summary',question_no+4,'Что обычно выбирают отдельно для каждого пароля?',ARRAY['Случайную соль','Общую длину хэша','Номер вопроса'],1,'Соль индивидуальна. Она позволяет получить разные проверочные значения даже при одинаковых паролях.');
    UPDATE cryptolearn.topics SET revision = revision + 1 WHERE id = 'course:summary';
END;
$quiz$;

COMMIT;
