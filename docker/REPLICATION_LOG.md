---
venue: IROS
year: 2022
repo: rbdlabhaifa__Newton-PnP
url: https://github.com/rbdlabhaifa/Newton-PnP
commit: c0f072a
paper: "Newton-PnP: Real-time Visual Navigation for Autonomous Toy-Drones"
languages: C++
ros: none
upstream_docker: none
replication_files: Dockerfile, docker/bench.cpp, docker/CMakeLists.txt, docker/run_demo.sh
base_image: ubuntu:22.04
gpu_required: "no"
data: synthetic (paper's webcam/Tello ArUco+OptiTrack datasets not released)
demo: upstream ./NPnP example, then synthetic benchmark (12 pts, noise 0..10 px, 100 trials/level) of Newton-PnP vs OpenCV ITERATIVE/EPNP/EPNP+LM/SQPNP
run_command: docker build --progress=plain -t osrr/rbdlabhaifa__newton-pnp:demo . && docker run --rm --name osrr_npnp osrr/rbdlabhaifa__newton-pnp:demo
result: success
result_detail: "Newton-PnP exact at 0 noise, 0 failures in 1100 trials; at 10 px median rot err 1.88 deg = SQPnP 1.88 (same global optimum), EPnP 2.43, ITERATIVE 2.06; but ~8 ms/call vs 30-60 us SQPnP/EPnP (host load ~15); [demo] RESULT: PASS"
fixes: DualVar.h uses std::optional without <optional> (GCC 11) -> build with CMAKE_CXX_FLAGS="-include optional"; added benchmark program (upstream has only a 7-point hard-coded example)
image_size: 1.38 GB
build_minutes: 1.5
work_minutes: 20
date: "2026-12-06"
---

## Summary
Newton-PnP is a small C++ library (OpenCV + Eigen) implementing a globally optimal PnP solver via an SOS/SDP
dual solved by a barrier method with Newton steps. It builds on Ubuntu 22.04 with OpenCV 4.5.4 after
force-including `<optional>`. The upstream example runs. Because the paper's real datasets (webcam and Tello
with ArUco markers and OptiTrack ground truth) are not released, I wrote a synthetic benchmark against OpenCV's
solvers. Newton-PnP gives the same accuracy as SQPnP, which is also globally optimal for the same object-space
cost. It is better than plain EPnP and about equal to ITERATIVE/EPnP+LM, which minimize reprojection error.
In this build it is 50-250x slower than the OpenCV solvers.

## Repository
- Upstream: `CMakeLists.txt` builds a single `NPnP` executable from `src/main.cpp` plus the solver sources.
  The README asks for OpenCV 3.4.16, Eigen 3.3 and Boost. It has no Docker files, tests, data or benchmark.
- `src/main.cpp` uses 7 hard-coded 2D/3D pairs that do not form a consistent pose, and prints R and t.
- API: `NewtonPnP(K, dist).newton_pnp(img, obj, FramePose&)`. It returns world->camera R and t. Pixels are
  converted to rays in float32.

## Steps
1. Read the README, CMake and sources. CPU-only C++, no NN, no ROS. Used a web-fetch subagent to read the
   paper's experimental section (arXiv 2203.02686 HTML). The paper evaluates on two real datasets (webcam and
   Tello, about 12 ArUco markers, OptiTrack GT), adding Gaussian noise of std k = 0..10 to the 2D points with
   10 repetitions. It compares against SDP (Schweighofer & Pinz), EPnP, EPnP+GN, DLS, RPnP, DLT and LHM. Its
   claims: errors 1.5x to 10x smaller than the non-optimal methods, identical results to SDP, and up to 33x
   faster than SDP. Fig. 2 numbers are only in the plot and no absolute times are given in the text.
2. Wrote the `Dockerfile` (ubuntu:22.04, apt `libopencv-dev` 4.5.4 so that SOLVEPNP_SQPNP exists,
   `libeigen3-dev`, `libboost-dev`). It builds the upstream project and `docker/` (bench) with `make -j3`.
3. First build failed:
   `src/PnP/DualVar.h:70:8: error: 'optional' in namespace 'std' does not name a template type`.
   Fixed without touching upstream files by passing `-DCMAKE_CXX_FLAGS="-include optional"`. After that the
   build succeeded in about 1.5 min.
4. `docker/bench.cpp` draws a random rotation, a translation with z of 4-8 m, and 12 points sampled in the
   640x480 frustum (f = 800 px, 1.5 m depth spread). It adds noise σ = 0..10 px and runs 100 trials per level.
   Metrics: geodesic rotation error, relative translation error, reprojection RMSE and wall time per call.
   PASS requires (a) median rotation error < 0.05° and 0 failures at σ = 0, and (b) median rotation error at
   σ = 10 within 1.5x of both SQPnP and EPnP.
5. Ran it: PASS. I also tried `-march=native` in a throwaway container: Newton-PnP was still 6.4-8.8 ms per
   call, so the slowness is not a missing-SIMD artifact.

## Result
Host load during the run: `uptime` load average 15.8 on 16 cores (other replications running), so absolute
times are inflated. The relative ordering is the meaningful part.
```
[demo] === upstream example: /npnp/build/NPnP ===
R: [0.87691504, -0.44522318, -0.18109742; 0.31358457, 0.81550092, -0.48643911; 0.36425909, 0.36977643, 0.85474014]
t: [0.42480037; 1.5774653; -5.7517991]
noise  solver           rot_med   rot_mean     t_med%   rep_rmse     us_med   fail
0      NewtonPnP         0.0000     0.0000     0.0000     0.0000     9240.2      0
0      CV_ITERATIVE      0.0000     0.0000     0.0000     0.0000      130.4      0
0      CV_EPNP           0.0000     0.0000     0.0000     0.0000       61.6      0
0      CV_SQPNP          0.0000     0.0000     0.0000     0.0000       29.6      0
5      NewtonPnP         0.9868     1.0588     0.6774     5.9030     7888.8      0
5      CV_ITERATIVE      0.9530     1.0325     0.5985     5.8825      143.2      0
5      CV_EPNP           1.1234     1.1975     0.7958     6.0596       48.2      0
5      CV_EPNP+LM        0.9530     1.0325     0.5985     5.8825      127.8      0
5      CV_SQPNP          0.9855     1.0594     0.6719     5.9068       47.0      0
10     NewtonPnP         1.8819     2.1316     1.4479    12.1242     8876.0      0
10     CV_ITERATIVE      2.0562     2.1406     1.1779    12.0240      178.6      0
10     CV_EPNP           2.4299     2.3645     1.5815    12.5679       56.8      0
10     CV_EPNP+LM        2.0562     2.1406     1.1779    12.0240      155.4      0
10     CV_SQPNP          1.8841     2.1291     1.4558    12.1280       60.3      0
[bench] noise=0: NewtonPnP median rot err 0.00000 deg, fails 0 -> OK
[bench] noise=10: NewtonPnP median rot err 1.8819 deg vs SQPnP 1.8841 vs EPnP 2.4299 -> OK
[demo] RESULT: PASS
```
Comparison with the paper:
- Global optimality: confirmed in practice. At every noise level Newton-PnP and SQPnP agree to about 1%,
  which is expected because both minimize the same object-space cost. This matches the paper's statement
  that NPnP "outputs the exact same results" as the optimal SDP.
- Accuracy relative to the other methods: Newton-PnP beats plain EPnP by about 1.1-1.3x. It is equal to or
  slightly worse than OpenCV ITERATIVE / EPnP+LM, which minimize image-space reprojection error, the metric
  the noise is added in. The paper's "1.5x up to 10x smaller error" was not reproduced on this synthetic
  setup. The paper's real data, its competitor set (DLS, RPnP, DLT, LHM, SDP in their implementations) and its
  Euler-angle metric are not available here, so this is not a direct contradiction.
- Speed: about 8 ms per call on this x86 host under load, compared with 30-60 µs for SQPnP/EPnP and
  130-180 µs for ITERATIVE. The paper only claims "up to 33x faster than SDP" and gives no absolute times. I
  could not test that claim because no SDP solver is included. OpenCV's SQPnP reaches the same optimum about
  150x faster.

## How to reproduce
```
git clone -b osrr-replication https://github.com/OpenSourceRoboticsRepos/rbdlabhaifa__Newton-PnP.git
cd rbdlabhaifa__Newton-PnP
docker build --progress=plain -t osrr/rbdlabhaifa__newton-pnp:demo .
docker run --rm --name osrr_npnp osrr/rbdlabhaifa__newton-pnp:demo
docker run --rm --name osrr_npnp -e TRIALS=200 -e NPTS=50 -e SEED=1 osrr/rbdlabhaifa__newton-pnp:demo
```

## Limitations / notes
- The paper's datasets are not released. The Raspberry Pi Zero / Tello on-board demo needs hardware and was
  not attempted.
- The synthetic setup is my own: 12 non-planar points, uniform depth spread, pixel noise. Results are
  medians over 100 trials, single seed.
- The upstream example uses inconsistent 2D/3D input, so its printed pose is not meaningful. It only shows
  that the solver runs.
- Timings were taken on a shared host (load about 15/16 cores) and single-shot per call (no warm-up
  averaging). The Newton-PnP wrapper also uses float32 for K^-1 and the ray conversion.
- OpenCV 4.5.4 was used instead of the tested 3.4.16, so that SQPnP is available. No API incompatibility
  showed up.
