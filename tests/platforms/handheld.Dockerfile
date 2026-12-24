# A handheld to try packages on: 64-bit ARM programs run on an emulated processor, with the libraries of Debian 11, which are older than
# those of any device. Its scripts are run by Debian's own bash and Python 3.9.
FROM debian/eol:bullseye@sha256:d0294ba97c2993442bb5f9771dcde63b47a332da38cf15ebd02311bd4f11714c
RUN sed -i -e 's/^deb /# deb /' -e 's/^# deb \(http:\/\/snapshot\)/deb [check-valid-until=no] \1/' /etc/apt/sources.list \
 && dpkg --add-architecture arm64 && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get -o Acquire::Retries=5 install -y --no-install-recommends \
    qemu-user unzip xvfb openbox imagemagick curl ca-certificates openssl python3 libsdl2-2.0-0:arm64 libgles2:arm64 libegl1:arm64 libegl-mesa0:arm64 \
    libgl1:arm64 libgl1-mesa-dri:arm64 libudev1:arm64
