ARG dist=alpine
ARG tag=latest
FROM ${dist}:${tag}

LABEL org.opencontainers.image.authors="Sukchan Lee <acetcom@gmail.com>" \
      org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

RUN apk update && \
    apk add --no-cache \
        alpine-sdk \
        bison \
        flex \
        git \
        cmake \
        meson \
        bash \
        linux-headers \
        bsd-compat-headers \
        yaml-dev \
        lksctp-tools-dev \
        gnutls-dev \
        libgcrypt-dev \
        libidn-dev \
        mongo-c-driver-dev \
        libmicrohttpd-dev \
        curl-dev \
        nghttp2-dev \
        talloc-dev \
        c-ares-dev \
        iproute2
