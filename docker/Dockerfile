# The image KaiJam is built and tested in: the Switch 2 devkit (libounce
# 20261127 or newer, which reaches the microphone through aud:u), with the
# host gcc, make and python3 it already has.
#   docker build -t kaijam-devkit docker
ARG DEVKIT_IMAGE=ounce-devkit:20261127
FROM ${DEVKIT_IMAGE}
RUN command -v gcc && command -v make && command -v python3 && command -v setarch  && test -f /opt/devkitpro/portlibs/switch2/lib/libEGL.a
WORKDIR /src
