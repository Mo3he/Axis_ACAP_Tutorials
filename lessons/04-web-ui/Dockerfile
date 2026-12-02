# Foundations 4: a web page for your app, served through the camera.
# Build with ./build.sh 04-web-ui from the repo root.
ARG ARCH=aarch64
ARG SDK_VERSION=12.10.0
ARG UBUNTU_VERSION=24.04

FROM docker.io/axisecp/acap-native-sdk:${SDK_VERSION}-${ARCH}-ubuntu${UBUNTU_VERSION} AS build
WORKDIR /opt/app
COPY lessons/04-web-ui/app/ ./
COPY LICENSE ./
# On AXIS OS 13 an unsigned app installs only if its vendorId matches your
# Developer Mode app. VENDOR_ID=<yours> ./build.sh <lesson> sets it here.
ARG VENDOR_ID
RUN if [ -n "$VENDOR_ID" ]; then \
        jq --arg id "$VENDOR_ID" '.acapPackageConf.setup.vendorId = $id' manifest.json > m.tmp && \
        mv m.tmp manifest.json; \
    fi
RUN . /opt/axis/acapsdk/environment-setup* && acap-build .

FROM scratch
COPY --from=build /opt/app/*.eap /
