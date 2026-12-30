# Multi-stage image so ANY Linux distro can run tor_to_me with zero local deps.
# Build: docker build -t tor_to_me .
# Run:   docker run --rm -it --user "$(id -u):$(id -g)" \
#          -v "$HOME/Downloads:/downloads" -v tor_to_me_data:/data tor_to_me
#
# Finished files are saved in /downloads, so always mount a folder there: anything not
# mounted is deleted with the container. /data keeps resume progress between runs.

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

ENV HOME=/data XDG_DOWNLOAD_DIR=/downloads
# Writable by any user so the container can run as your own user, not root
RUN mkdir -p /data /downloads && chmod 777 /data /downloads
WORKDIR /downloads

ENTRYPOINT ["tor_to_me"]
