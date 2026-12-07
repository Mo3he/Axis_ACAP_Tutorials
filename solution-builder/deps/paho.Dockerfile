# Eclipse Paho MQTT C, as in the IoT track, lesson 2. This app uses its
#    asynchronous client (libpaho-mqtt3a), which the same build makes.
ARG PAHO_VERSION=1.3.16
WORKDIR /opt/build
SHELL ["/bin/bash", "-o", "pipefail", "-c"]
RUN curl -fsSL "https://github.com/eclipse-paho/paho.mqtt.c/archive/refs/tags/v${PAHO_VERSION}.tar.gz" | tar -xz
RUN . /opt/axis/acapsdk/environment-setup* && \
    cmake -S "paho.mqtt.c-${PAHO_VERSION}" -B paho-build \
        -D CMAKE_C_COMPILER="${CC%-gcc*}-gcc" -D CMAKE_C_FLAGS="${CC#*-gcc}" \
        -D CMAKE_INSTALL_PREFIX=/opt/paho -D CMAKE_BUILD_TYPE=Release \
        -D PAHO_BUILD_STATIC=TRUE -D PAHO_BUILD_SHARED=FALSE -D PAHO_WITH_SSL=FALSE \
        -D PAHO_BUILD_SAMPLES=FALSE -D PAHO_ENABLE_TESTING=FALSE && \
    cmake --build paho-build -j "$(nproc)" && \
    cmake --install paho-build
