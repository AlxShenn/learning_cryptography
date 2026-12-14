#!/bin/sh
set -eu
export PGHOST="${PGHOST:-localhost}"
export PGDATABASE="${PGDATABASE:-cryptolearn}"

# Копирование и восстановление выполняет владелец БД, без запуска Qt.
case "${1:-start}" in
    backup)
        umask 077
        dir="$HOME/CryptoLearn/backups"
        mkdir -p "$dir"
        file=$(mktemp "$dir/$(date +%Y%m%d-%H%M%S)-XXXXXX")
        trap 'rm -f "$file"' EXIT
        pg_dump -Fc -d "$PGDATABASE" --exclude-table-data=cryptolearn_private.login_sessions -f "$file"
        pg_restore --list "$file" >/dev/null
        mv "$file" "$file.dump"
        echo "Резервная копия: $file.dump"
        exit 0 ;;
    restore)
        if [ "$#" -ne 3 ]; then echo 'Использование: ./run.sh restore файл.dump новая_база' >&2; exit 1; fi
        case "$3" in ''|*[!a-zA-Z0-9_]*) echo 'Имя базы: буквы A–Z, a–z, цифры и _.' >&2; exit 1;; esac
        pg_restore --list -- "$2" >/dev/null
        createdb -E UTF8 -T template0 "$3"
        pg_restore --single-transaction --no-owner -d "$3" -- "$2"
        echo "Восстановлено в новую базу: $3"
        exit 0 ;;
    start) ;;
    *) echo 'Использование: ./run.sh [start|backup|restore файл.dump новая_база]' >&2; exit 1 ;;
esac

cd "$(dirname "$0")"
export PGUSER="${PGUSER:-cryptolearn_reader}"
cmake -S . -B build
cmake --build build --parallel "${JOBS:-2}"
exec ./build/learningCryptography
