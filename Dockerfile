FROM python:3.11-slim-bookworm AS base
WORKDIR /app
ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1

FROM base AS platformio
RUN python -m pip install --no-cache-dir platformio==6.2.0
COPY platformio.ini ./

# Native simulation only needs ArduinoJson, not an ESP32 toolchain.
FROM platformio AS host-build
RUN apt-get update && apt-get install -y --no-install-recommends g++ \
    && rm -rf /var/lib/apt/lists/* \
    && mkdir /libs \
    && pio pkg install --global --storage-dir /libs \
        --library "$(awk '/^[[:space:]]*bblanchon\/ArduinoJson@/ {print $1}' platformio.ini)"
COPY firmware/include/ firmware/include/
COPY firmware/src/ firmware/src/
COPY tests/serial.cpp tests/
RUN g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include -I/libs/ArduinoJson/src \
    tests/serial.cpp firmware/src/app/*.cpp firmware/src/drivers/*.cpp \
    firmware/src/protocol/*.cpp -o /usr/local/bin/test-serial

FROM platformio AS host-tests
COPY --from=host-build /usr/local/bin/test-serial /usr/local/bin/
COPY firmware/monitor/ firmware/monitor/
COPY tests/*.py tests/
USER nobody
CMD ["sh", "-c", "test-serial && echo 'PASS: native C++ firmware simulation' && exec python -m unittest discover -s tests -v"]

FROM base AS study
WORKDIR /app/reference
ENV MPLBACKEND=Agg MPLCONFIGDIR=/tmp/matplotlib PYTHONUTF8=1
COPY reference/pyproject.toml ./
COPY reference/ml/glucose_ce/ ml/glucose_ce/
RUN python -m pip install --no-cache-dir ".[lint]"
COPY reference/ml/config/ ml/config/
COPY reference/ml/data/ ml/data/
COPY reference/tools/study/ tools/study/
CMD ["python", "tools/study/run_once.py"]

FROM platformio AS build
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
