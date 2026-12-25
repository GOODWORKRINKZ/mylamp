# What builds the lamp's firmware and the QEMU that runs it, see README.md.
FROM python:3.11-slim
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential ca-certificates curl git xz-utils \
      libgcrypt20 libglib2.0-0 libpixman-1-0 libsdl2-2.0-0 libslirp0 \
 && rm -rf /var/lib/apt/lists/*
RUN curl -fsSL https://nodejs.org/dist/v20.18.1/node-v20.18.1-linux-x64.tar.xz \
  | tar -xJ -C /usr/local --strip-components=1
RUN curl -fsSL https://github.com/espressif/qemu/releases/download/esp-develop-9.2.2-20261109/qemu-riscv32-softmmu-esp_develop_9.2.2_20261109-x86_64-linux-gnu.tar.xz \
  | tar -xJ -C /usr/local --strip-components=1
RUN pip install --no-cache-dir platformio==6.1.18 esptool==4.8.1
RUN git config --global --add safe.directory '*'
WORKDIR /work
