FROM python:3.11-slim-bookworm AS build
WORKDIR /app
ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1
RUN python -m pip install --no-cache-dir platformio==6.2.0
COPY platformio.ini ./
COPY firmware/scripts/link_map.py firmware/scripts/
COPY firmware/boards/ firmware/boards/
RUN pio pkg install -e yolo_uno
COPY firmware/ firmware/
COPY scripts/build_firmware.py scripts/
RUN python scripts/build_firmware.py

FROM scratch AS firmware
COPY --from=build /app/.pio/build/yolo_uno/firmware.bin /
COPY --from=build /app/.pio/build/yolo_uno/firmware.elf /
COPY --from=build /app/.pio/build/yolo_uno/firmware.map /
