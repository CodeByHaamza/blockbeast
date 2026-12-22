FROM debian:trixie-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev libpq-dev libssl-dev libcjson-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN make -j"$(nproc)"

FROM debian:trixie-slim
RUN apt-get update && apt-get install -y --no-install-recommends libpq5 libssl3t64 libcjson1 \
    && rm -rf /var/lib/apt/lists/* && useradd --system --no-create-home blockbeast
COPY --from=build /src/build/blockbeast-server /src/build/blockbeast-bot /src/build/blockbeast /usr/local/bin/
USER blockbeast
EXPOSE 8080
HEALTHCHECK --interval=10s --timeout=3s --retries=5 CMD ["bash", "-c", "</dev/tcp/127.0.0.1/${BB_PORT:-8080}"]
CMD ["blockbeast-server"]
