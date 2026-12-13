// Synthetic benchmark: Newton-PnP (this repo) vs OpenCV solvePnP variants.
// Added for the OSRR replication; not part of upstream.
#include "NewtonPnP/NewtonPnP.h"
#include "FramePose/FramePose.h"
#include <opencv2/calib3d.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>
#include <vector>

struct Stat { std::vector<double> rot, tr, rep, us; int fail = 0; };

static double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}
static double mean(const std::vector<double> &v) {
  double s = 0; for (double x : v) s += x; return v.empty() ? NAN : s / v.size();
}

static double rot_err_deg(const Eigen::Matrix3d &R, const Eigen::Matrix3d &Rg) {
  double c = ((R.transpose() * Rg).trace() - 1.0) / 2.0;
  c = std::max(-1.0, std::min(1.0, c));
  return std::acos(c) * 180.0 / M_PI;
}

int main(int argc, char **argv) {
  int trials = argc > 1 ? atoi(argv[1]) : 100;
  int npts = argc > 2 ? atoi(argv[2]) : 12;
  unsigned seed = argc > 3 ? (unsigned)atoi(argv[3]) : 42;
  std::mt19937 rng(seed);
  std::uniform_real_distribution<double> U(-1, 1);

  const double f = 800, cx = 320, cy = 240;
  cv::Mat K = (cv::Mat_<double>(3, 3) << f, 0, cx, 0, f, cy, 0, 0, 1);
  cv::Mat dist = cv::Mat::zeros(4, 1, CV_64F);
  NewtonPnP npnp(K, dist);

  std::vector<std::string> names = {"NewtonPnP", "CV_ITERATIVE", "CV_EPNP", "CV_EPNP+LM", "CV_SQPNP"};
  std::vector<double> noises = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};

  printf("[bench] n=%d points, %d trials per noise level, f=%.0f px, 640x480, seed=%u\n", npts, trials, f, seed);
  printf("[bench] metrics: rotation geodesic error [deg], relative translation error [%%], reprojection RMSE [px], runtime per call [us]\n");
  printf("%-6s %-13s %10s %10s %10s %10s %10s %6s\n", "noise", "solver", "rot_med", "rot_mean", "t_med%", "rep_rmse", "us_med", "fail");

  std::map<std::string, std::map<double, Stat>> all;
  for (double sigma : noises) {
    std::normal_distribution<double> N(0, sigma > 0 ? sigma : 1e-12);
    std::map<std::string, Stat> st;
    for (int tr = 0; tr < trials; ++tr) {
      // random ground-truth pose: rotation via random axis-angle, camera ~4-8 m from object centre
      cv::Mat rvec_gt = (cv::Mat_<double>(3, 1) << U(rng) * M_PI, U(rng) * M_PI, U(rng) * M_PI);
      cv::Mat Rg_cv; cv::Rodrigues(rvec_gt, Rg_cv);
      // generate points in camera frame inside the frustum, then map to world
      std::vector<cv::Point3d> obj; std::vector<cv::Point2d> img, img_clean;
      cv::Mat tvec_gt = (cv::Mat_<double>(3, 1) << U(rng) * 0.5, U(rng) * 0.5, 6 + 2 * U(rng));
      for (int i = 0; i < npts; ++i) {
        double z = tvec_gt.at<double>(2) + 1.5 * U(rng);
        double u = 320 + 300 * U(rng), v = 240 + 220 * U(rng);
        cv::Mat Xc = (cv::Mat_<double>(3, 1) << (u - cx) / f * z, (v - cy) / f * z, z);
        cv::Mat Xw = Rg_cv.t() * (Xc - tvec_gt);
        obj.emplace_back(Xw.at<double>(0), Xw.at<double>(1), Xw.at<double>(2));
        img_clean.emplace_back(u, v);
        img.emplace_back(u + (sigma > 0 ? N(rng) : 0), v + (sigma > 0 ? N(rng) : 0));
      }
      Eigen::Matrix3d Rg; Eigen::Vector3d tg;
      for (int r = 0; r < 3; ++r) { tg(r) = tvec_gt.at<double>(r); for (int c = 0; c < 3; ++c) Rg(r, c) = Rg_cv.at<double>(r, c); }

      for (auto &name : names) {
        Eigen::Matrix3d R; Eigen::Vector3d t; bool ok = false;
        auto t0 = std::chrono::steady_clock::now();
        if (name == "NewtonPnP") {
          FramePose fp;
          ok = npnp.newton_pnp(img, obj, fp);
          R = fp.rmat; t = fp.tvec;
        } else {
          cv::Mat rv, tv; int flag = cv::SOLVEPNP_ITERATIVE;
          if (name == "CV_EPNP" || name == "CV_EPNP+LM") flag = cv::SOLVEPNP_EPNP;
          if (name == "CV_SQPNP") flag = cv::SOLVEPNP_SQPNP;
          ok = cv::solvePnP(obj, img, K, dist, rv, tv, false, flag);
          if (ok && name == "CV_EPNP+LM") cv::solvePnPRefineLM(obj, img, K, dist, rv, tv);
          if (ok) {
            cv::Mat Rc; cv::Rodrigues(rv, Rc);
            for (int r = 0; r < 3; ++r) { t(r) = tv.at<double>(r); for (int c = 0; c < 3; ++c) R(r, c) = Rc.at<double>(r, c); }
          }
        }
        auto t1 = std::chrono::steady_clock::now();
        Stat &s = st[name];
        double us = std::chrono::duration<double, std::micro>(t1 - t0).count();
        if (!ok || !R.allFinite() || !t.allFinite()) { s.fail++; continue; }
        s.us.push_back(us);
        s.rot.push_back(rot_err_deg(R, Rg));
        s.tr.push_back(100.0 * (t - tg).norm() / tg.norm());
        double e2 = 0;
        for (int i = 0; i < npts; ++i) {
          Eigen::Vector3d X(obj[i].x, obj[i].y, obj[i].z), xc = R * X + t;
          double du = f * xc(0) / xc(2) + cx - img[i].x, dv = f * xc(1) / xc(2) + cy - img[i].y;
          e2 += du * du + dv * dv;
        }
        s.rep.push_back(std::sqrt(e2 / npts));
      }
    }
    for (auto &name : names) {
      Stat &s = st[name];
      printf("%-6.0f %-13s %10.4f %10.4f %10.4f %10.4f %10.1f %6d\n", sigma, name.c_str(), median(s.rot), mean(s.rot),
             median(s.tr), median(s.rep), median(s.us), s.fail);
      all[name][sigma] = s;
    }
  }

  // Pass criteria
  auto &np0 = all["NewtonPnP"][0];
  auto &np10 = all["NewtonPnP"][10];
  auto &sq10 = all["CV_SQPNP"][10];
  auto &ep10 = all["CV_EPNP"][10];
  bool exact = median(np0.rot) < 0.05 && np0.fail == 0;
  bool comparable = median(np10.rot) <= 1.5 * median(sq10.rot) && median(np10.rot) <= 1.5 * median(ep10.rot);
  printf("[bench] noise=0: NewtonPnP median rot err %.5f deg, fails %d -> %s\n", median(np0.rot), np0.fail, exact ? "OK" : "BAD");
  printf("[bench] noise=10: NewtonPnP median rot err %.4f deg vs SQPnP %.4f vs EPnP %.4f -> %s\n", median(np10.rot),
         median(sq10.rot), median(ep10.rot), comparable ? "OK" : "BAD");
  printf("[demo] RESULT: %s\n", exact && comparable ? "PASS" : "FAIL");
  return exact && comparable ? 0 : 1;
}
