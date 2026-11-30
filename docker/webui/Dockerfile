FROM node:22-bookworm-slim

LABEL org.opencontainers.image.authors="Sukchan Lee <acetcom@gmail.com>" \
      org.opencontainers.image.vendor="Globex Industries" \
      org.opencontainers.image.title="Globex5GS" \
      org.opencontainers.image.source="https://github.com/GLOBEXIndustries/Globex5GS"

COPY webui /usr/src/globex5gs/webui

WORKDIR /usr/src/globex5gs/webui
RUN npm clean-install && \
    npm run build

CMD ["npm", "run", "start"]

EXPOSE 9999
