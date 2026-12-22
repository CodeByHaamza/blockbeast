# Compile le serveur avec un détecteur d'erreurs et joue tous les tests contre une vraie base.
#   docker build -f server/tests/Dockerfile --build-arg SANITIZE=thread .
FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev libpq-dev libssl-dev libcjson-dev \
        cppcheck postgresql util-linux python3-pytest python3-pytest-xdist python3-pyte \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /work
COPY data data
COPY db db
COPY tools tools
COPY server server
ARG SANITIZE=address,undefined
ENV SANITIZE=${SANITIZE}
RUN make -C server -j"$(nproc)" SANITIZE="$SANITIZE"
CMD ["server/tests/run.sh"]
