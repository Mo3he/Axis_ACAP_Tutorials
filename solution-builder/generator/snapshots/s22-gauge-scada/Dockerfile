# Gauge in a SCADA system: OPC UA values and alarms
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

# The SDK has no OpenCV, so build it: a fixed version, checked against its
#    checksum, with only the two parts the lessons use (core and imgproc).
#    It's built as a static library, which is linked into the app, and
#    installed in the SDK's sysroot, where pkg-config finds it.
#    The OpenCV lessons have this same step, so an image that built one reuses it.
ARG OPENCV_VERSION=4.11.0
ARG OPENCV_SHA256=9a7c11f924eff5f8d8070e297b322ee68b9227e003fd600d4b8122198091665f
WORKDIR /opt/build
RUN curl -fsSL -o opencv.tar.gz "https://github.com/opencv/opencv/archive/${OPENCV_VERSION}.tar.gz" && \
    echo "${OPENCV_SHA256}  opencv.tar.gz" | sha256sum -c - && \
    tar -xzf opencv.tar.gz && \
    rm opencv.tar.gz
RUN . /opt/axis/acapsdk/environment-setup* && \
    if [ "$ARCH" = armv7hf ]; then \
        toolchain=arm-gnueabi.toolchain.cmake; \
    else \
        toolchain=aarch64-gnu.toolchain.cmake; \
    fi && \
    cmake -S "opencv-${OPENCV_VERSION}" -B opencv-build \
        -D CMAKE_TOOLCHAIN_FILE="$PWD/opencv-${OPENCV_VERSION}/platforms/linux/$toolchain" \
        -D CMAKE_C_COMPILER="${CC%-gcc*}-gcc" -D CMAKE_C_FLAGS="${CC#*-gcc}" \
        -D CMAKE_CXX_COMPILER="${CXX%-g++*}-g++" -D CMAKE_CXX_FLAGS="${CXX#*-g++}" \
        -D CMAKE_INSTALL_PREFIX="$SDKTARGETSYSROOT/usr" -D CMAKE_BUILD_TYPE=Release \
        -D BUILD_LIST=core,imgproc -D BUILD_SHARED_LIBS=OFF -D OPENCV_GENERATE_PKGCONFIG=ON \
        -D BUILD_TESTS=OFF -D BUILD_PERF_TESTS=OFF -D BUILD_EXAMPLES=OFF -D BUILD_opencv_apps=OFF \
        -D WITH_CAROTENE=OFF -D WITH_IPP=OFF -D WITH_ITT=OFF -D WITH_OPENCL=OFF \
        -D WITH_JPEG=OFF -D WITH_PNG=OFF -D WITH_TIFF=OFF -D WITH_WEBP=OFF -D WITH_OPENJPEG=OFF \
        -D WITH_OPENEXR=OFF -D WITH_FFMPEG=OFF -D WITH_GSTREAMER=OFF -D WITH_GTK=OFF \
        -D WITH_V4L=OFF -D WITH_PROTOBUF=OFF -D WITH_ADE=OFF && \
    cmake --build opencv-build -j "$(nproc)" && \
    cmake --install opencv-build

# open62541 1.5.10, an OPC UA stack, as in the Industrial track, lessons 3 and 7:
#    events and alarms (Alarms & Conditions), and the full standard address
#    space, which has the alarm types. That address space is built from the
#    OPC Foundation's node set, which open62541 keeps as a git submodule, not
#    in its download: so it's downloaded too, at the commit open62541 uses.
RUN apt-get update && \
    apt-get install -y --no-install-recommends python3 && \
    rm -rf /var/lib/apt/lists/*
ARG OPEN62541_VERSION=1.5.10
ARG OPEN62541_SHA256=b05e47734e2e39c0b00511ed6dc22e71f1b5bf7864b86280653a5128d171c0ed
ARG UA_NODESET_COMMIT=257db9ad98ee7ba4b67d3500b54bfc9d744a36af
ARG UA_NODESET_SHA256=b8ab371bb616dcc09d4f001a7e3a9ac925e347a9061c39cf971912263d21a395
WORKDIR /opt/build
RUN curl -fsSL -o open62541.tar.gz "https://github.com/open62541/open62541/archive/refs/tags/v${OPEN62541_VERSION}.tar.gz" && \
    echo "${OPEN62541_SHA256}  open62541.tar.gz" | sha256sum -c - && \
    tar -xzf open62541.tar.gz && \
    rm open62541.tar.gz
RUN curl -fsSL -o ua-nodeset.tar.gz "https://github.com/OPCFoundation/UA-Nodeset/archive/${UA_NODESET_COMMIT}.tar.gz" && \
    echo "${UA_NODESET_SHA256}  ua-nodeset.tar.gz" | sha256sum -c - && \
    mkdir -p "open62541-${OPEN62541_VERSION}/deps/ua-nodeset" && \
    tar -xzf ua-nodeset.tar.gz --strip-components=1 -C "open62541-${OPEN62541_VERSION}/deps/ua-nodeset" && \
    rm ua-nodeset.tar.gz
RUN . /opt/axis/acapsdk/environment-setup* && \
    cmake -S "open62541-${OPEN62541_VERSION}" -B open62541-build \
        -D CMAKE_INSTALL_PREFIX="$SDKTARGETSYSROOT/usr" -D CMAKE_BUILD_TYPE=MinSizeRel \
        -D BUILD_SHARED_LIBS=OFF -D UA_BUILD_EXAMPLES=OFF \
        -D UA_ENABLE_SUBSCRIPTIONS_EVENTS=ON -D UA_ENABLE_SUBSCRIPTIONS_ALARMS_CONDITIONS=ON -D UA_NAMESPACE_ZERO=FULL && \
    cmake --build open62541-build -j "$(nproc)" && \
    cmake --install open62541-build

# Build the app. The camera shows the package's LICENSE file.
WORKDIR /opt/app
COPY app/ ./
# Add the notices of the libraries and models in the package.
RUN { cat LICENSE; \
      printf '\n\n==== Third-party software in this package ====\n\n'; \
      printf 'OpenCV %s, modules core and imgproc, linked into the app.\n' "$OPENCV_VERSION"; \
      printf 'Source: https://github.com/opencv/opencv/tree/%s\n' "$OPENCV_VERSION"; \
      printf 'License: Apache License 2.0, below.\n\n'; \
      cat "/opt/build/opencv-${OPENCV_VERSION}/COPYRIGHT"; echo; cat "/opt/build/opencv-${OPENCV_VERSION}/LICENSE"; \
      printf '\n\n---- zlib, bundled with OpenCV and linked into the app ----\n\n'; \
      cat "/opt/build/opencv-${OPENCV_VERSION}/3rdparty/zlib/LICENSE"; \
      src="/opt/build/open62541-${OPEN62541_VERSION}"; \
      printf '\n\n---- open62541 %s, linked into the app ----\n' "$OPEN62541_VERSION"; \
      printf 'Source: https://github.com/open62541/open62541/tree/v%s\n' "$OPEN62541_VERSION"; \
      printf 'License: Mozilla Public License 2.0, below. Its source, unchanged, is at the address above.\n\n'; \
      cat "$src/LICENSE"; \
      printf '\n\n---- Libraries bundled with open62541 (deps/) and linked into the app ----\n'; \
      for f in base64.c cj5.c dtoa.c itoa.c libc_time.c mp_printf.c musl_inet_pton.c parse_num.c \
               pcg_basic.c utf8.c yxml.h ziptree.c open62541_queue.h; do \
          printf '\n-- deps/%s --\n' "$f"; \
          awk 'NR == 1 && /^\/\// { line = 1 } line { if (!/^\/\//) exit; print; next } \
               /icens|Redistribution/ { seen = 1 } { print } seen && /\*\// { exit }' "$src/deps/$f"; \
      done; \
      printf '\n\n---- The OPC Foundation node set (deps/ua-nodeset), built into the app ----\n'; \
      printf 'Source: https://github.com/OPCFoundation/UA-Nodeset/tree/%s\n\n' "$UA_NODESET_COMMIT"; \
      sed -n '/<!--/,/-->/{/<!--/d;/-->/q;p}' "$src/deps/ua-nodeset/Schema/Opc.Ua.NodeSet2.xml"; \
      printf '\n\n---- Apache License 2.0, for deps/pcg_basic.c ----\n\n'; \
      cat /usr/share/common-licenses/Apache-2.0; \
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
