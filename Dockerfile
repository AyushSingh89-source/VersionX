FROM debian:bookworm-slim AS builder
RUN apt-get update && apt-get install -y --no-install-recommends cmake g++ make libssl-dev libgtest-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j2 && ctest --test-dir build --output-on-failure
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends libssl3 && rm -rf /var/lib/apt/lists/*
COPY --from=builder /src/build/vx /usr/local/bin/vx
WORKDIR /repo
ENTRYPOINT ["vx"]
CMD ["--help"]
