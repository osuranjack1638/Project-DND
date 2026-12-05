FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    cmake \
    g++ \
    make \
    ca-certificates \
    curl \
    libssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j

CMD ["./build/ProjectDND"]