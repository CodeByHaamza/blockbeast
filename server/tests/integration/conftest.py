"""Lance un vrai serveur sur une vraie base PostgreSQL, vidée à chaque module."""

import itertools
import os
import pathlib
import subprocess
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))

from blockbeast_client import connect  # noqa: E402

BUILD = pathlib.Path(os.environ.get("BB_BUILD", ROOT / "server" / "build"))
BOT_TOKEN = "jeton-de-test"
NAMES = itertools.count(1)


def psql(*args, database=None):
    command = ["psql", "-v", "ON_ERROR_STOP=1", "-qtAX"] + (["-d", database] if database else [])
    return subprocess.run([*command, *args], check=True, capture_output=True, text=True).stdout.strip()


class Server:
    def __init__(self, database, port, log, **env):
        self.database, self.port, self.log = database, port, log
        self.env = os.environ | {
            "PGDATABASE": database, "BB_PORT": str(port), "BB_BOT_TOKEN": BOT_TOKEN, "BB_REQUEST_TIMEOUT": "60",
        } | env
        self.start()

    def start(self):
        with open(self.log, "a", encoding="utf-8") as log:
            self.process = subprocess.Popen(
                [BUILD / "blockbeast-server"], env=self.env, stdin=subprocess.DEVNULL, stdout=log, stderr=log)
        self.connect().close()

    def stop(self):
        self.process.terminate()
        return self.process.wait(20)

    def connect(self):
        return connect(self.port)

    def sql(self, query):
        return psql("-c", query, database=self.database)


@pytest.fixture(scope="module")
def make_server(tmp_path_factory, worker_index):
    """Fabrique de serveurs, chacun avec sa base et son port."""
    servers = []

    def make(**env):
        number = worker_index * 50 + next(NAMES)
        database = f"bb_test_{number}"
        psql("-c", f"DROP DATABASE IF EXISTS {database}", "-c", f"CREATE DATABASE {database}", database="postgres")
        for script in sorted((ROOT / "db").glob("0*.sql")):
            psql("-f", str(script), database=database)
        server = Server(database, 18000 + number, tmp_path_factory.mktemp("logs") / "server.log", **env)
        servers.append(server)
        return server

    yield make
    for server in servers:
        code = server.process.poll()
        code = server.stop() if code is None else code
        log = server.log.read_text(encoding="utf-8")
        # Un détecteur (ASAN, UBSAN, TSAN) qui parle fait échouer le module.
        assert code == 0 and "Sanitizer" not in log and "runtime error" not in log, log[-6000:]


@pytest.fixture(scope="session")
def worker_index():
    return int(os.environ.get("PYTEST_XDIST_WORKER", "gw0")[2:])


@pytest.fixture(scope="module")
def server(make_server):
    return make_server()


@pytest.fixture
def player(server):
    """Fabrique de joueurs inscrits et connectés, déconnectés en fin de test."""
    clients = []

    def make(name=None):
        client = server.connect()
        clients.append(client)
        client.name = name or f"joueur{next(NAMES)}"
        client.profile = client.register(client.name)
        return client

    yield make
    for client in clients:
        client.close()
