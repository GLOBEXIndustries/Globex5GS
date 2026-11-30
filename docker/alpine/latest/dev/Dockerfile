ARG dist=alpine
ARG tag=latest
ARG username=globex5gs
FROM ${username}/${dist}-${tag}-globex5gs-base

LABEL org.opencontainers.image.authors="Sukchan Lee <acetcom@gmail.com>" \
      org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

COPY setup.sh /root

RUN apk update && \
    apk add --no-cache \
        vim \
        sudo

ARG username=globex5gs
RUN adduser -D -u 2000 "${username}" && \
    echo "${username} ALL=(root) NOPASSWD:ALL" > /etc/sudoers.d/${username} && \
    chmod 0440 /etc/sudoers.d/${username}

WORKDIR /home/${username}
