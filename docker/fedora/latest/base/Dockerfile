ARG dist=fedora
ARG tag=latest
FROM ${dist}:${tag}

LABEL org.opencontainers.image.authors="Sukchan Lee <acetcom@gmail.com>" \
      org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

RUN dnf -y install \
        python3 \
        ninja-build \
        gcc \
        gcc-c++ \
        flex \
        bison \
        git \
        cmake \
        lksctp-tools-devel \
        libidn-devel \
        gnutls-devel \
        libgcrypt-devel \
        openssl-devel \
        cyrus-sasl-devel \
        libyaml-devel \
        mongo-c-driver-devel \
        libmicrohttpd-devel \
        libcurl-devel \
        libnghttp2-devel \
        libtalloc-devel \
        c-ares-devel \
        iproute

RUN dnf -y install meson
