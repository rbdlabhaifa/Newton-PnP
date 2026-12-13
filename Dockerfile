# Newton-PnP (IROS 2022) - replication image (CPU only, no ROS).
#
# Build:  docker build --progress=plain -t osrr/rbdlabhaifa__newton-pnp:demo .
# Run:    docker run --rm --name osrr_npnp osrr/rbdlabhaifa__newton-pnp:demo
#         (runs the upstream example ./NPnP, then a synthetic benchmark comparing Newton-PnP with
#          OpenCV solvePnP ITERATIVE / EPNP / EPNP+LM / SQPNP for noise std 0..10 px; prints
#          "[demo] RESULT: PASS|FAIL")
# Options: docker run --rm -e TRIALS=200 -e NPTS=50 -e SEED=1 osrr/rbdlabhaifa__newton-pnp:demo
#
# Ubuntu 22.04 gives OpenCV 4.5.4 (has SOLVEPNP_SQPNP); upstream was tested with OpenCV 3.4.16 / Eigen 3.3.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential cmake libopencv-dev libeigen3-dev libboost-dev \
    && rm -rf /var/lib/apt/lists/*
COPY . /npnp
# DualVar.h uses std::optional without #include <optional> (GCC 11 no longer pulls it in transitively):
# force-include it instead of editing upstream sources.
ARG JOBS=3
RUN cd /npnp && mkdir -p build && cd build && cmake -DCMAKE_CXX_FLAGS="-include optional" .. && make -j${JOBS} \
 && cd /npnp/docker && mkdir -p build && cd build && cmake -DCMAKE_CXX_FLAGS="-include optional" .. && make -j${JOBS}
WORKDIR /npnp
# run as an unprivileged user (the demo only reads the built binaries)
RUN useradd -m -u 1000 demo
USER demo
CMD ["/npnp/docker/run_demo.sh"]
