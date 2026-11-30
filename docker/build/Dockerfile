ARG dist=ubuntu
ARG tag=latest
ARG username=globex5gs
FROM ${username}/${dist}-${tag}-globex5gs-base

LABEL org.opencontainers.image.authors="Sukchan Lee <acetcom@gmail.com>" \
      org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

WORKDIR /globex5gs
COPY docker/build/setup.sh /root
COPY ./ /globex5gs

RUN meson setup build --sysconfdir=/etc --localstatedir=/var -Dinstall_host_configuration=false && \
    ninja -C build && \
    DESTDIR=/tmp/globex5gs-stage meson install -C build && \
    cp -a /tmp/globex5gs-stage/. / && \
    rm -rf /tmp/globex5gs-stage
