FROM alpine:3.22

RUN apk add --no-cache flock
COPY build.sh /usr/local/bin/lab2-worker

ENV DATA_DIR=/data
STOPSIGNAL SIGTERM
ENTRYPOINT ["/bin/sh", "/usr/local/bin/lab2-worker"]
