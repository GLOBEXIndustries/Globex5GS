ARG tag=22.04
FROM ubuntu:${tag}

LABEL org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

COPY ./*.deb /tmp/globex5gs-packages/
RUN apt-get update && \
    apt-get install -y --no-install-recommends /tmp/globex5gs-packages/*.deb && \
    rm -rf /tmp/globex5gs-packages /var/lib/apt/lists/*

WORKDIR /root
