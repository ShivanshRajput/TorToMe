# Multi-stage image so ANY Linux distro can run tor_to_me with zero local deps.
# Build: docker build -t tor_to_me .
# Run:   docker run --rm -it -v "$HOME/Downloads:/downloads" tor_to_me

FROM ubuntu:24.04 AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake pkg-config \
    libboost-program-options-dev libtorrent-rasterbar-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j \
    && cmake --install build --prefix /opt/tor_to_me

FROM ubuntu:24.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    libboost-program-options1.83.0 \
    libtorrent-rasterbar2.0t64 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

COPY --from=builder /opt/tor_to_me/bin/tor_to_me /usr/local/bin/tor_to_me
COPY --from=builder /opt/tor_to_me/share/doc/tor_to_me /usr/local/share/doc/tor_to_me

ENV HOME=/data
RUN mkdir -p /data/Downloads
WORKDIR /data/Downloads

ENTRYPOINT ["tor_to_me"]
