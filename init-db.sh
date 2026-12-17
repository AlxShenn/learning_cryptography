#!/bin/sh
psql -v ON_ERROR_STOP=1 -U "$POSTGRES_USER" -d "$POSTGRES_DB" -f /db/init.sql || exit 1
psql -v ON_ERROR_STOP=1 -U "$POSTGRES_USER" -d "$POSTGRES_DB" \
  -c "ALTER ROLE cryptolearn_editor PASSWORD '${EDITOR_PASSWORD}';" || exit 1
psql -v ON_ERROR_STOP=1 -U "$POSTGRES_USER" -d "$POSTGRES_DB" \
  -c "ALTER ROLE cryptolearn_reader PASSWORD '${READER_PASSWORD}';" || exit 1
