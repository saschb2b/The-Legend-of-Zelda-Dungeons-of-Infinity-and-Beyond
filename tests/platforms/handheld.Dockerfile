# A handheld to try packages on: 64-bit ARM programs run on an emulated processor, with the libraries of Debian 11, which are older than
# those of any device. PortMaster is the real one, and its scripts are run by Debian's own bash and Python 3.9.
FROM debian/eol:bullseye@sha256:d0294ba97c2993442bb5f9771dcde63b47a332da38cf15ebd02311bd4f11714c
RUN sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list \
 && dpkg --add-architecture arm64 && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends \
    qemu-user unzip xz-utils xvfb openbox imagemagick curl ca-certificates openssl python3 procps libsdl2-2.0-0:arm64 libgles2:arm64 libegl1:arm64 \
    libegl-mesa0:arm64 libgl1:arm64 libgl1-mesa-dri:arm64 libudev1:arm64
RUN mkdir -m 777 -p /roms/ports && cd /roms/ports \
 && curl -sSfL -o pm.zip https://github.com/PortsMaster/PortMaster-GUI/releases/download/2026.12.16-1557/PortMaster.zip \
 && echo '08020f6bbe77421d87f32093d5672993c5f5e4f7a24fa9d9ce80b3b883d8c4cf  pm.zip' | sha256sum -c - && unzip -q pm.zip && rm pm.zip \
 && mv PortMaster/gptokeyb PortMaster/gptokeyb.arm \
 && printf '#!/bin/sh\nexec qemu-aarch64 "$0.arm" "$@"\n' > PortMaster/gptokeyb \
 && printf '#!/bin/sh\n[ "$1" = -m ] && echo aarch64 || exec /bin/uname "$@"\n' > /usr/local/bin/uname \
 && chmod +x PortMaster/gptokeyb /usr/local/bin/uname && chmod -R a+rwX PortMaster
