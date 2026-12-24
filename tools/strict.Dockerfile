# The computer on which GitHub checks the engine (.github/workflows/ci.yml, job "engine"), with the same compilers: GCC 13 and Clang 18.
# For `tools/beyond.py strict`. GitHub's own image has the compilers, CMake and Python already.
FROM ubuntu:24.04
RUN apt-get update -qq && DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    ninja-build libsdl2-dev libegl-dev libgles-dev libgl1-mesa-dri \
    cmake g++ clang ccache python3 && rm -rf /var/lib/apt/lists/*
