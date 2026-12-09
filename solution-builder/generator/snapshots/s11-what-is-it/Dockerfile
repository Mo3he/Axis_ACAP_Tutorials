# What the camera sees, shown in Home Assistant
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

# The classifier's model: MobileNetV2, 8-bit quantized, trained on ImageNet
#    (1000 classes), from Google's Coral test data, as in Computer vision
#    lesson 2. Pinned to a commit and checked by SHA-256, so every build uses
#    exactly the same model. The names start with "classify" so they can't
#    clash with another part's model.
ARG CLASSIFY_MODEL_BASE=https://raw.githubusercontent.com/google-coral/test_data/104342d2d3480b3e66203073dac24f4e2dbb4c41
WORKDIR /opt/app/model
RUN curl -fsSL -o classify.tflite "$CLASSIFY_MODEL_BASE/mobilenet_v2_1.0_224_quant.tflite" && \
    curl -fsSL -o classify-labels.txt "$CLASSIFY_MODEL_BASE/imagenet_labels.txt" && \
    curl -fsSL -o classify-LICENSE.txt "$CLASSIFY_MODEL_BASE/LICENSE" && \
    printf '%s\n' "7aad0c74c5e3c06e5eb3c827e13304fdd68a83da6087d92ee169c24ff9fd4776  classify.tflite" "b8aaeb5630c62626a7d124a05c0e14230a7ffdd2136a31d0190a4fb71c1d82f1  classify-labels.txt" "f9946796a8a5bd5981565142fa42e3b0cc36aef6f80e86beaf5905b3c0fef1b5  classify-LICENSE.txt" >SHA256SUMS && \
    sha256sum -c SHA256SUMS && rm SHA256SUMS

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
      printf '\n\n---- model/classify.tflite and model/classify-labels.txt ----\n'; \
      printf '%s\n' "MobileNetV2, 8-bit quantized, trained on ImageNet, with its ImageNet labels, by Google, from the Coral test data." \
        "Source: https://github.com/google-coral/test_data/tree/${CLASSIFY_MODEL_BASE##*/}" \
        "License: Apache License 2.0, below."; \
      echo; cat model/classify-LICENSE.txt; \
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
# -a adds extra files, such as a model, to the package.
RUN . /opt/axis/acapsdk/environment-setup* && \
    acap-build . -a model/classify.tflite -a model/classify-labels.txt
