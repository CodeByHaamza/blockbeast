#!/bin/bash
# Joue tous les tests du serveur dans le conteneur de server/tests/Dockerfile.
set -euo pipefail
cd "$(dirname "$0")/.."

pgbin=$(echo /usr/lib/postgresql/*/bin)
install -d -o postgres /tmp/pg
su postgres -c "$pgbin/initdb -D /tmp/pg/data -A trust -U postgres >/dev/null \
    && $pgbin/pg_ctl -D /tmp/pg/data -o '-c fsync=off -c max_connections=200 -k /tmp' -w start >/dev/null"
export PGHOST=/tmp PGUSER=postgres

env -u SANITIZE make -s test
cppcheck --enable=warning,performance,portability --check-level=exhaustive --error-exitcode=1 --std=c11 --quiet \
    --suppress=missingIncludeSystem --suppress=normalCheckLevelMaxBranches -Iinclude -j"$(nproc)" src
python3 ../tools/gen_cards_sql.py --check

# ThreadSanitizer refuse de démarrer quand les adresses sont tirées au hasard.
runner=()
[ "${SANITIZE:-}" = thread ] && runner=(setarch -R)
"${runner[@]}" python3 -m pytest -q -p no:cacheprovider -n 4 --dist loadfile tests/integration
