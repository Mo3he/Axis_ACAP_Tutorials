# Object Analytics count on the video and over MQTT
# Build it with ./build.sh in this folder.
ARG ARCH=aarch64
ARG SDK_VERSION=12.10.0
ARG UBUNTU_VERSION=24.04

FROM docker.io/axisecp/acap-native-sdk:${SDK_VERSION}-${ARCH}-ubuntu${UBUNTU_VERSION}
ARG ARCH
# A failing command in a pipe (curl | tar) fails the build.
SHELL ["/bin/bash", "-o", "pipefail", "-c"]

# CMake, which the libraries below are built with.
RUN apt-get update && \
    apt-get install -y --no-install-recommends cmake && \
    rm -rf /var/lib/apt/lists/*

# Eclipse Paho MQTT C, as in the IoT track, lesson 2. This app uses its
#    asynchronous client (libpaho-mqtt3a), which the same build makes.
ARG PAHO_VERSION=1.3.16
WORKDIR /opt/build
RUN curl -fsSL "https://github.com/eclipse-paho/paho.mqtt.c/archive/refs/tags/v${PAHO_VERSION}.tar.gz" | tar -xz
RUN . /opt/axis/acapsdk/environment-setup* && \
    cmake -S "paho.mqtt.c-${PAHO_VERSION}" -B paho-build \
        -D CMAKE_C_COMPILER="${CC%-gcc*}-gcc" -D CMAKE_C_FLAGS="${CC#*-gcc}" \
        -D CMAKE_INSTALL_PREFIX=/opt/paho -D CMAKE_BUILD_TYPE=Release \
        -D PAHO_BUILD_STATIC=TRUE -D PAHO_BUILD_SHARED=FALSE -D PAHO_WITH_SSL=FALSE \
        -D PAHO_BUILD_SAMPLES=FALSE -D PAHO_ENABLE_TESTING=FALSE && \
    cmake --build paho-build -j "$(nproc)" && \
    cmake --install paho-build

# Build the app. The camera shows the package's LICENSE file.
WORKDIR /opt/app
COPY app/ ./
# Add the notices of the libraries and models in the package.
RUN { cat LICENSE; \
      printf '\n\n==== Third-party software in this package ====\n\n'; \
      printf '\n\n---- Eclipse Paho MQTT C %s, linked into the app ----\n' "$PAHO_VERSION"; \
      printf 'Source: https://github.com/eclipse-paho/paho.mqtt.c/tree/v%s\n' "$PAHO_VERSION"; \
      printf 'License: Eclipse Distribution License 1.0, below.\n\n'; \
      cat "/opt/build/paho.mqtt.c-${PAHO_VERSION}/NOTICE"; echo; cat "/opt/build/paho.mqtt.c-${PAHO_VERSION}/edl-v10"; \
    } > LICENSE.full && mv LICENSE.full LICENSE
# The manifest has placeholder vendor details. Set your own with
# VENDOR="Your Company" VENDOR_ID=<your Developer Mode vendorId> ./build.sh
ARG VENDOR
ARG VENDOR_ID
RUN if [ -n "$VENDOR" ]; then \
        jq --arg v "$VENDOR" '.acapPackageConf.setup.vendor = $v' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi && \
    if [ -n "$VENDOR_ID" ]; then \
        jq --arg id "$VENDOR_ID" '.acapPackageConf.setup.vendorId = $id' manifest.json > m.tmp && mv m.tmp manifest.json; \
    fi
RUN . /opt/axis/acapsdk/environment-setup* && acap-build .
