# Hard hat check with camera events
# Build it with ./build.sh in this folder.
ARG ARCH=aarch64
ARG SDK_VERSION=12.10.0
ARG UBUNTU_VERSION=24.04

FROM docker.io/axisecp/acap-native-sdk:${SDK_VERSION}-${ARCH}-ubuntu${UBUNTU_VERSION}
ARG ARCH
# A failing command in a pipe (curl | tar) fails the build.
SHELL ["/bin/bash", "-o", "pipefail", "-c"]

# Your own detector's models: one YOLOv5 model per chip, with its output
#    scale and the labels. As it comes, these are Computer vision lesson 5's
#    hard hat sample models, from the tutorial's repository, pinned to a
#    commit and checked by SHA-256. To use your own, put your exported files
#    in app/model/ with these names (custom-artpec9.tflite, ...): the
#    COPY below replaces the sample with them. The names start with "custom"
#    so they can't clash with another part's model.
ARG CUSTOM_MODEL_BASE=https://raw.githubusercontent.com/Mo3he/Axis_ACAP_Tutorial_CV/ee11a7216feb10f8c38cb62f524c8a7c72f8ed35/lessons/05-train/app/model
WORKDIR /opt/app/model
RUN for f in artpec9.tflite artpec9.txt artpec8.tflite artpec8.txt labels.txt YOLOv5_LICENSE.txt; do \
        curl -fsSL -o "custom-$f" "$CUSTOM_MODEL_BASE/$f" || exit 1; \
    done && \
    printf '%s\n' "1bb8590807487547f31a4cfd3d6888d6dbcad6ceaca8c8a21f788919cbae541b  custom-artpec9.tflite" "6c8e446ce2cf286a8f523829efa5b0dff2a0473ee037a7a92ce7721b26dd8f9c  custom-artpec9.txt" "a5d7f817e66f2cfb11ea2c7c79413b7c31c483b471d9c7b22d5ee904c2c4b2cd  custom-artpec8.tflite" "8ffa45a15687eaee29f8ab47e603853c14adcbbb0c5d478fcad79d84628c92b0  custom-artpec8.txt" "f8acd74186f3d94efcafb1b1551a77110937d62930d02ad1b970f99991d515be  custom-labels.txt" "4df3c306dddaaf4baffdff5ca820cc679ac8cd6dc263c6a74517783e42fa7a3b  custom-YOLOv5_LICENSE.txt" >SHA256SUMS && \
    sha256sum -c SHA256SUMS && rm SHA256SUMS

# Build the app. The camera shows the package's LICENSE file.
WORKDIR /opt/app
COPY app/ ./
# Add the notices of the libraries and models in the package.
RUN { cat LICENSE; \
      printf '\n\n==== Third-party software in this package ====\n\n'; \
      printf '\n\n---- model/custom-artpec8.tflite and model/custom-artpec9.tflite ----\n'; \
      printf '%s\n' \
        "YOLOv5n hard hat detectors, trained for the tutorial from YOLOv5 by Ultralytics with" \
        "Axis's patches for ARTPEC-8 and ARTPEC-9. They are licensed under the GNU AGPL 3.0, below." \
        "" \
        "Their source: the training kit in lessons/05-train/train of" \
        "https://github.com/Mo3he/Axis_ACAP_Tutorial_CV, which builds them from" \
        "https://github.com/ultralytics/yolov5 (commit 95ebf68f92196975e53ebc7e971d0130432ad107)" \
        "and https://github.com/AxisCommunications/axis-model-zoo/blob/main/docs/yolov5.md" \
        "" \
        "Training data: the Hard Hats dataset by Roboflow Universe Projects," \
        "https://universe.roboflow.com/roboflow-universe-projects/hard-hats-fhbh5," \
        "licensed under CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/)." \
        ""; \
      echo; cat model/custom-YOLOv5_LICENSE.txt; \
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
    acap-build . -a model/custom-artpec9.tflite -a model/custom-artpec9.txt -a model/custom-artpec8.tflite -a model/custom-artpec8.txt -a model/custom-labels.txt
