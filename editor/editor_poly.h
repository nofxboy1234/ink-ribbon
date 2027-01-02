#ifndef IR_EDITOR_POLY_H
#define IR_EDITOR_POLY_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "editor_model.h"

struct EdUnionResult {
  std::vector<Vec2> poly;
  std::vector<std::vector<Vec2>> holes;
};

struct EdUnionProjectStats {
  int islands = 0;
  int vertices = 0;
  int absorbed = 0;
  std::vector<uint32_t> result_uids;
};

struct EdWallFace {
  std::vector<Vec2> poly;
  std::vector<std::vector<Vec2>> holes;
  std::vector<EdCurveCtrl> poly_curves;
  std::vector<uint32_t> boundary_uids;
  double area = 0.0;
};

struct EdWallRoomSyncStats {
  int created = 0;
  int updated = 0;
  int removed = 0;
  std::vector<uint32_t> created_uids;
};

struct EdWallRoomDefaults {
  float label_size = ED_DEFAULT_ROOM_LABEL_SIZE;
  bool initially_revealed = true;
  bool initially_outlined = false;
  std::string reveal_section;
  int reveal_order = 0;
  bool outline_only = false;
  int color_mode = 0;
};

namespace ed_poly_detail {

static inline double signed_area(const std::vector<Vec2> &p) {
  double a = 0.0;
  if (p.size() < 3) return 0.0;
  for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
    a += (double)p[j].x * (double)p[i].y -
         (double)p[i].x * (double)p[j].y;
  }
  return a * 0.5;
}

static inline Vec2 lerp(const Vec2 &a, const Vec2 &b, double t) {
  return Vec2{ (float)((double)a.x + ((double)b.x - (double)a.x) * t),
               (float)((double)a.y + ((double)b.y - (double)a.y) * t) };
}

static inline bool point_in_poly_strict(const std::vector<Vec2> &poly,
                                        float x, float y) {
  return ed_point_in_poly(poly, x, y);
}

static inline bool point_in_room(const std::vector<Vec2> &poly,
                                 const std::vector<std::vector<Vec2>> &holes,
                                 float x, float y) {
  if (!ed_point_in_poly(poly, x, y)) return false;
  for (const auto &h : holes) {
    if (ed_point_in_poly(h, x, y)) return false;
  }
  return true;
}

static inline float point_seg_dist2(const Vec2 &p, const Vec2 &a,
                                    const Vec2 &b) {
  double dx = (double)b.x - (double)a.x;
  double dy = (double)b.y - (double)a.y;
  double l2 = dx * dx + dy * dy;
  if (l2 < 1e-12) {
    double ex = (double)p.x - (double)a.x;
    double ey = (double)p.y - (double)a.y;
    return (float)(ex * ex + ey * ey);
  }
  double t = ((double)p.x - (double)a.x) * dx +
             ((double)p.y - (double)a.y) * dy;
  t /= l2;
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  double qx = (double)a.x + dx * t;
  double qy = (double)a.y + dy * t;
  double ex = (double)p.x - qx;
  double ey = (double)p.y - qy;
  return (float)(ex * ex + ey * ey);
}

static inline bool segments_touch_or_cross(const Vec2 &a, const Vec2 &b,
                                           const Vec2 &c, const Vec2 &d,
                                           double eps) {
  double abx = (double)b.x - (double)a.x;
  double aby = (double)b.y - (double)a.y;
  double cdx = (double)d.x - (double)c.x;
  double cdy = (double)d.y - (double)c.y;
  double den = abx * cdy - aby * cdx;
  if (std::fabs(den) > 1e-9) {
    double acx = (double)c.x - (double)a.x;
    double acy = (double)c.y - (double)a.y;
    double t = (acx * cdy - acy * cdx) / den;
    double u = (acx * aby - acy * abx) / den;
    if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) return true;
  }
  double e2 = eps * eps;
  if (point_seg_dist2(a, c, d) <= e2) return true;
  if (point_seg_dist2(b, c, d) <= e2) return true;
  if (point_seg_dist2(c, a, b) <= e2) return true;
  if (point_seg_dist2(d, a, b) <= e2) return true;
  return false;
}

static inline Vec2 find_interior_point(
    const std::vector<Vec2> &poly,
    const std::vector<std::vector<Vec2>> &holes) {
  if (poly.size() < 3) return Vec2{ 0.0f, 0.0f };
  double minx = poly[0].x, maxx = poly[0].x;
  double miny = poly[0].y, maxy = poly[0].y;
  double area2 = 0.0, cx = 0.0, cy = 0.0;
  for (size_t i = 0; i < poly.size(); i++) {
    const Vec2 &p = poly[i];
    const Vec2 &q = poly[(i + 1) % poly.size()];
    if (p.x < minx) minx = p.x;
    if (p.x > maxx) maxx = p.x;
    if (p.y < miny) miny = p.y;
    if (p.y > maxy) maxy = p.y;
    double cr = (double)p.x * (double)q.y - (double)q.x * (double)p.y;
    area2 += cr;
    cx += ((double)p.x + (double)q.x) * cr;
    cy += ((double)p.y + (double)q.y) * cr;
  }
  Vec2 bbox_c{ (float)((minx + maxx) * 0.5),
               (float)((miny + maxy) * 0.5) };
  auto inside = [&](float x, float y) {
    return point_in_room(poly, holes, x, y);
  };
  if (std::fabs(area2) > 1e-6) {
    Vec2 c{ (float)(cx / (3.0 * area2)),
            (float)(cy / (3.0 * area2)) };
    if (inside(c.x, c.y)) return c;
  }
  if (inside(bbox_c.x, bbox_c.y)) return bbox_c;
  /* Fan triangle centroids. */
  for (size_t i = 1; i + 1 < poly.size(); i++) {
    const Vec2 &a = poly[0];
    const Vec2 &b = poly[i];
    const Vec2 &c = poly[i + 1];
    Vec2 t{ (a.x + b.x + c.x) / 3.0f, (a.y + b.y + c.y) / 3.0f };
    if (inside(t.x, t.y)) return t;
  }
  /* Grid scan, choosing the inside sample closest to the bbox center. */
  Vec2 best = bbox_c;
  bool found = false;
  double best_d2 = 1e30;
  const int steps = 48;
  for (int iy = 0; iy <= steps; iy++) {
    float y = (float)(miny + (maxy - miny) *
                              ((double)iy / (double)steps));
    for (int ix = 0; ix <= steps; ix++) {
      float x = (float)(minx + (maxx - minx) *
                                ((double)ix / (double)steps));
      if (!inside(x, y)) continue;
      double dx = (double)x - (double)bbox_c.x;
      double dy = (double)y - (double)bbox_c.y;
      double d2 = dx * dx + dy * dy;
      if (d2 < best_d2) {
        best_d2 = d2;
        best = Vec2{ x, y };
        found = true;
      }
    }
  }
  if (found) return best;
  return bbox_c;
}

struct VTable {
  std::vector<Vec2> pts;
  int get(const Vec2 &p, float tol = 0.01f) {
    float tol2 = tol * tol;
    for (size_t i = 0; i < pts.size(); i++) {
      float dx = pts[i].x - p.x;
      float dy = pts[i].y - p.y;
      if (dx * dx + dy * dy <= tol2) return (int)i;
    }
    pts.push_back(p);
    return (int)pts.size() - 1;
  }
};

} /* namespace ed_poly_detail */

namespace ed_wall_room_detail {

using namespace ed_poly_detail;

static constexpr float kWallRoomSnapTol = 1.5f;
static constexpr int kArcSegs = 12;
static constexpr double kMinFaceArea = 25.0;

static inline bool point_in_loop(const std::vector<Vec2> &poly, float x,
                                 float y) {
  return ed_point_in_poly(poly, x, y);
}

static inline Vec2 quad_point(const Vec2 &p0, const Vec2 &c, const Vec2 &p1,
                              double t) {
  double u = 1.0 - t;
  return Vec2{ (float)(u * u * p0.x + 2.0 * u * t * c.x + t * t * p1.x),
               (float)(u * u * p0.y + 2.0 * u * t * c.y + t * t * p1.y) };
}

static inline std::vector<Vec2> flatten_face_outer(const EdWallFace &face,
                                                   int segs = 12) {
  std::vector<Vec2> out;
  size_t n = face.poly.size();
  if (n == 0) return out;
  if (segs < 1) segs = 1;
  out.reserve(n * (size_t)(segs + 1));
  for (size_t i = 0; i < n; i++) {
    const Vec2 &p0 = face.poly[i];
    const Vec2 &p1 = face.poly[(i + 1) % n];
    bool curved = i < face.poly_curves.size() && face.poly_curves[i].active;
    if (!curved) {
      out.push_back(p0);
      continue;
    }
    Vec2 c{ face.poly_curves[i].cx, face.poly_curves[i].cy };
    for (int s = 0; s < segs; s++) {
      out.push_back(quad_point(p0, c, p1, (double)s / (double)segs));
    }
  }
  return out;
}

static inline bool face_contains(const EdWallFace &face,
                                 const std::vector<Vec2> &flat_outer,
                                 float x, float y) {
  if (!point_in_loop(flat_outer, x, y)) return false;
  for (const auto &h : face.holes) {
    if (point_in_loop(h, x, y)) return false;
  }
  return true;
}

static inline Vec2 face_interior_point(const EdWallFace &face) {
  std::vector<Vec2> flat = flatten_face_outer(face, 16);
  if (flat.size() < 3) return find_interior_point(face.poly, face.holes);
  float minx = flat[0].x, maxx = flat[0].x;
  float miny = flat[0].y, maxy = flat[0].y;
  double area2 = 0.0, cx = 0.0, cy = 0.0;
  for (size_t i = 0; i < flat.size(); i++) {
    const Vec2 &p = flat[i];
    const Vec2 &q = flat[(i + 1) % flat.size()];
    if (p.x < minx) minx = p.x;
    if (p.x > maxx) maxx = p.x;
    if (p.y < miny) miny = p.y;
    if (p.y > maxy) maxy = p.y;
    double cr = (double)p.x * (double)q.y - (double)q.x * (double)p.y;
    area2 += cr;
    cx += ((double)p.x + (double)q.x) * cr;
    cy += ((double)p.y + (double)q.y) * cr;
  }
  Vec2 bbox_c{ (float)((minx + maxx) * 0.5),
               (float)((miny + maxy) * 0.5) };
  Vec2 centroid = bbox_c;
  if (std::fabs(area2) > 1e-6) {
    centroid = Vec2{ (float)(cx / (3.0 * area2)),
                     (float)(cy / (3.0 * area2)) };
  }
  auto inside = [&](float x, float y) {
    return face_contains(face, flat, x, y);
  };
  auto min_wall_dist = [&](float x, float y) {
    Vec2 p{ x, y };
    double best2 = 1e30;
    auto scan = [&](const std::vector<Vec2> &loop) {
      size_t n = loop.size();
      if (n < 2) return;
      for (size_t i = 0, j = n - 1; i < n; j = i++) {
        double d2 = point_seg_dist2(p, loop[j], loop[i]);
        if (d2 < best2) best2 = d2;
      }
    };
    scan(flat);
    for (const auto &h : face.holes) scan(h);
    return (float)std::sqrt(best2 > 0.0 ? best2 : 0.0);
  };
  Vec2 tie_ref = bbox_c;
  if (inside(centroid.x, centroid.y)) {
    tie_ref = centroid;
  } else if (inside(bbox_c.x, bbox_c.y)) {
    tie_ref = bbox_c;
  }
  struct FaceCand {
    Vec2 p;
    float min_d;
  };
  std::vector<FaceCand> cands;
  float max_min_d = -1.0f;
  auto eval = [&](float x, float y) {
    if (!inside(x, y)) return;
    float d = min_wall_dist(x, y);
    cands.push_back(FaceCand{ Vec2{ x, y }, d });
    if (d > max_min_d) max_min_d = d;
  };
  eval(centroid.x, centroid.y);
  eval(bbox_c.x, bbox_c.y);
  const int grid = 24;
  double bw = (double)maxx - (double)minx;
  double bh = (double)maxy - (double)miny;
  if (bw > 1e-6 && bh > 1e-6) {
    for (int iy = 0; iy < grid; iy++) {
      float y = (float)((double)miny + ((double)iy + 0.5) * bh / grid);
      for (int ix = 0; ix < grid; ix++) {
        float x = (float)((double)minx + ((double)ix + 0.5) * bw / grid);
        eval(x, y);
      }
    }
  }
  if (cands.empty()) return find_interior_point(flat, face.holes);
  Vec2 best = cands[0].p;
  double best_tie = 1e30;
  for (const auto &c : cands) {
    if (c.min_d < max_min_d - 1.0f) continue;
    double dx = (double)c.p.x - (double)tie_ref.x;
    double dy = (double)c.p.y - (double)tie_ref.y;
    double d2 = dx * dx + dy * dy;
    if (d2 < best_tie) {
      best_tie = d2;
      best = c.p;
    }
  }
  return best;
}

static inline void collect_face_samples(const EdWallFace &face,
                                        std::vector<Vec2> &out) {
  out.clear();
  std::vector<Vec2> flat = flatten_face_outer(face, 12);
  if (flat.size() < 3) return;
  float minx = flat[0].x, maxx = flat[0].x;
  float miny = flat[0].y, maxy = flat[0].y;
  for (const auto &p : flat) {
    if (p.x < minx) minx = p.x;
    if (p.x > maxx) maxx = p.x;
    if (p.y < miny) miny = p.y;
    if (p.y > maxy) maxy = p.y;
  }
  const int grid = 12;
  double bw = (double)maxx - (double)minx;
  double bh = (double)maxy - (double)miny;
  if (bw < 1e-6 || bh < 1e-6) return;
  out.reserve((size_t)(grid * grid + 1));
  for (int iy = 0; iy < grid; iy++) {
    double y = (double)miny + ((double)iy + 0.5) * bh / (double)grid;
    for (int ix = 0; ix < grid; ix++) {
      double x = (double)minx + ((double)ix + 0.5) * bw / (double)grid;
      if (face_contains(face, flat, (float)x, (float)y)) {
        out.push_back(Vec2{ (float)x, (float)y });
      }
    }
  }
  if (out.empty()) {
    Vec2 ip = face_interior_point(face);
    out.push_back(ip);
  }
}

struct RawSeg {
  int u = 0;
  int v = 0;
  uint32_t wall_uid = 0;
  bool is_arc = false;
  float t_lo = 0.0f;
  float t_hi = 0.0f;
  float cx = 0.0f;
  float cy = 0.0f;
};

struct EdgeCurve {
  bool active = false;
  uint32_t wall_uid = 0;
  float t_a = 0.0f;
  float t_b = 0.0f;
  float cx = 0.0f;
  float cy = 0.0f;
};

struct AtomicEdge {
  int a = 0;
  int b = 0;
  EdgeCurve curve;
  std::vector<uint32_t> wall_uids;
};

struct HalfStep {
  int v_from = 0;
  int v_to = 0;
  bool arc = false;
  uint32_t wall_uid = 0;
  float t_from = 0.0f;
  float t_to = 0.0f;
  float cx = 0.0f;
  float cy = 0.0f;
};

struct OutStep {
  int v_from = 0;
  int v_to = 0;
  bool curve = false;
  float cx = 0.0f;
  float cy = 0.0f;
};

struct FaceCycle {
  std::vector<int> halfs;
  std::vector<int> verts;
  std::vector<Vec2> pts;
  std::vector<uint32_t> uids;
  double area = 0.0;
  int comp = -1;
};

struct FaceBuild {
  EdWallFace face;
  double outer_area = 0.0;
  std::vector<double> hole_areas;
  int comp = -1;
};

static inline double loop_signed_area(const std::vector<Vec2> &p) {
  double a = 0.0;
  size_t n = p.size();
  if (n < 3) return 0.0;
  for (size_t i = 0, j = n - 1; i < n; j = i++) {
    a += (double)p[j].x * (double)p[i].y -
         (double)p[i].x * (double)p[j].y;
  }
  return a * 0.5;
}

static inline void add_unique_uid(std::vector<uint32_t> &uids, uint32_t uid) {
  if (uid == 0) return;
  if (std::find(uids.begin(), uids.end(), uid) == uids.end()) {
    uids.push_back(uid);
  }
}

static inline bool vec_near(const Vec2 &a, const Vec2 &b, float tol) {
  return std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol;
}

static inline bool poly_near(const std::vector<Vec2> &a,
                             const std::vector<Vec2> &b, float tol) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    if (!vec_near(a[i], b[i], tol)) return false;
  }
  return true;
}

static inline bool holes_near(const std::vector<std::vector<Vec2>> &a,
                              const std::vector<std::vector<Vec2>> &b,
                              float tol) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    if (!poly_near(a[i], b[i], tol)) return false;
  }
  return true;
}

static inline bool curves_near(const std::vector<EdCurveCtrl> &a,
                               const std::vector<EdCurveCtrl> &b, float tol) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    if (a[i].active != b[i].active) return false;
    if (a[i].active &&
        (std::fabs(a[i].cx - b[i].cx) > tol ||
         std::fabs(a[i].cy - b[i].cy) > tol)) {
      return false;
    }
  }
  return true;
}

static inline void simplify_loop(std::vector<Vec2> &pts) {
  bool changed = true;
  while (changed && pts.size() > 3) {
    changed = false;
    size_t n = pts.size();
    for (size_t i = 0; i < n; i++) {
      const Vec2 &a = pts[(i + n - 1) % n];
      const Vec2 &b = pts[i];
      const Vec2 &c = pts[(i + 1) % n];
      double abx = (double)b.x - (double)a.x;
      double aby = (double)b.y - (double)a.y;
      double bcx = (double)c.x - (double)b.x;
      double bcy = (double)c.y - (double)b.y;
      double lab = std::sqrt(abx * abx + aby * aby);
      double lbc = std::sqrt(bcx * bcx + bcy * bcy);
      if (lab < 1e-6 || lbc < 1e-6) {
        pts.erase(pts.begin() + (long)i);
        changed = true;
        break;
      }
      double cr = abx * bcy - aby * bcx;
      double dt = abx * bcx + aby * bcy;
      if (std::fabs(cr) <= 1e-2 * lab * lbc && dt > 0.0) {
        pts.erase(pts.begin() + (long)i);
        changed = true;
        break;
      }
    }
  }
}

static inline void build_face_polygon(
    const FaceCycle &cyc, const std::vector<HalfStep> &hsteps,
    std::vector<OutStep> &steps_out) {
  steps_out.clear();
  size_t n = hsteps.size();
  if (n == 0) return;

  auto is_cont = [&](size_t i, size_t j) {
    if (i >= n || j >= n) return false;
    const HalfStep &a = hsteps[i];
    const HalfStep &b = hsteps[j];
    if (!a.arc || !b.arc) return false;
    if (a.wall_uid != b.wall_uid) return false;
    if (std::fabs(a.t_to - b.t_from) > 1e-3f) return false;
    float da = a.t_to - a.t_from;
    float db = b.t_to - b.t_from;
    if (std::fabs(da) < 1e-9f || std::fabs(db) < 1e-9f) return false;
    if ((da > 0.0f) != (db > 0.0f)) return false;
    return true;
  };

  size_t start_idx = 0;
  bool found_break = false;
  for (size_t i = 0; i < n; i++) {
    size_t j = (i + 1) % n;
    if (!is_cont(i, j)) {
      start_idx = j;
      found_break = true;
      break;
    }
  }
  if (!found_break) start_idx = 0;

  size_t k = 0;
  while (k < n) {
    size_t i = (start_idx + k) % n;
    const HalfStep &hs = hsteps[i];
    if (hs.arc) {
      size_t len = 1;
      while (k + len < n) {
        size_t prev_i = (start_idx + k + len - 1) % n;
        size_t cur_i = (start_idx + k + len) % n;
        if (!is_cont(prev_i, cur_i)) break;
        len++;
      }
      float min_t = hs.t_from < hs.t_to ? hs.t_from : hs.t_to;
      float max_t = hs.t_from < hs.t_to ? hs.t_to : hs.t_from;
      for (size_t m = 1; m < len; m++) {
        const HalfStep &cur = hsteps[(start_idx + k + m) % n];
        min_t = std::min(min_t, std::min(cur.t_from, cur.t_to));
        max_t = std::max(max_t, std::max(cur.t_from, cur.t_to));
      }
      bool full = len < n && min_t <= 1e-3f && max_t >= 1.0f - 1e-3f;
      const HalfStep &last = hsteps[(start_idx + k + len - 1) % n];
      if (full && hs.v_from != last.v_to) {
        OutStep st;
        st.v_from = hs.v_from;
        st.v_to = last.v_to;
        st.curve = true;
        st.cx = hs.cx;
        st.cy = hs.cy;
        steps_out.push_back(st);
        k += len;
        continue;
      }
    }
    OutStep st;
    st.v_from = hs.v_from;
    st.v_to = hs.v_to;
    st.curve = false;
    steps_out.push_back(st);
    k++;
  }
  (void)cyc;
}

static inline bool build_wall_faces(const EdProject &proj, int floor,
                                    std::vector<EdWallFace> &out_faces) {
  out_faces.clear();
  VTable vt;
  std::vector<RawSeg> segs;

  auto add_seg = [&](const Vec2 &p0, const Vec2 &p1, const RawSeg &meta) {
    int u = vt.get(p0, kWallRoomSnapTol);
    int v = vt.get(p1, kWallRoomSnapTol);
    if (u == v) return;
    RawSeg s = meta;
    s.u = u;
    s.v = v;
    segs.push_back(s);
  };

  for (const auto &w : proj.walls) {
    if (w.floor != floor) continue;
    if (w.kind == EWALL_DECOR) continue;
    if (w.kind == EWALL_ARC) {
      Vec2 p0{ w.x0, w.y0 };
      Vec2 c{ w.cx, w.cy };
      Vec2 p1{ w.x1, w.y1 };
      Vec2 prev = p0;
      for (int i = 0; i < kArcSegs; i++) {
        float t0 = (float)i / (float)kArcSegs;
        float t1 = (float)(i + 1) / (float)kArcSegs;
        Vec2 q = quad_point(p0, c, p1, (double)t1);
        RawSeg meta;
        meta.wall_uid = w.uid;
        meta.is_arc = true;
        meta.t_lo = t0;
        meta.t_hi = t1;
        meta.cx = w.cx;
        meta.cy = w.cy;
        add_seg(prev, q, meta);
        prev = q;
      }
    } else {
      RawSeg meta;
      meta.wall_uid = w.uid;
      add_seg(Vec2{ w.x0, w.y0 }, Vec2{ w.x1, w.y1 }, meta);
    }
  }
  for (const auto &d : proj.doors) {
    if (d.floor != floor) continue;
    float half = (d.width + 4.0f) * 0.5f;
    if (half <= 0.0f) continue;
    Vec2 p0, p1;
    if (d.horizontal) {
      p0 = Vec2{ d.x - half, d.y };
      p1 = Vec2{ d.x + half, d.y };
    } else {
      p0 = Vec2{ d.x, d.y - half };
      p1 = Vec2{ d.x, d.y + half };
    }
    RawSeg meta;
    meta.wall_uid = d.uid;
    add_seg(p0, p1, meta);
  }
  if (segs.empty()) return false;

  /* Snap T-junction endpoints onto the segment interior they touch. */
  for (int pass = 0; pass < 2; pass++) {
    bool any = false;
    std::vector<Vec2> moved = vt.pts;
    std::vector<char> has_move(vt.pts.size(), 0);
    for (size_t vid = 0; vid < vt.pts.size(); vid++) {
      Vec2 P = vt.pts[vid];
      double best_d2 = (double)kWallRoomSnapTol * (double)kWallRoomSnapTol;
      Vec2 best_q = P;
      bool found = false;
      for (const auto &s : segs) {
        if (s.u == (int)vid || s.v == (int)vid) continue;
        const Vec2 &A = vt.pts[(size_t)s.u];
        const Vec2 &B = vt.pts[(size_t)s.v];
        double rx = (double)B.x - (double)A.x;
        double ry = (double)B.y - (double)A.y;
        double len2 = rx * rx + ry * ry;
        if (len2 < 1e-9) continue;
        double t = (((double)P.x - (double)A.x) * rx +
                    ((double)P.y - (double)A.y) * ry) / len2;
        if (t <= 1e-4 || t >= 1.0 - 1e-4) continue;
        double qx = (double)A.x + rx * t;
        double qy = (double)A.y + ry * t;
        double dx = (double)P.x - qx;
        double dy = (double)P.y - qy;
        double d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
          best_d2 = d2;
          best_q = Vec2{ (float)qx, (float)qy };
          found = true;
        }
      }
      if (found) {
        moved[vid] = best_q;
        has_move[vid] = 1;
        any = true;
      }
    }
    if (!any) break;
    for (size_t i = 0; i < moved.size(); i++) {
      if (has_move[i]) vt.pts[i] = moved[i];
    }
  }

  std::vector<std::vector<std::pair<double, int>>> splits(segs.size());
  for (size_t i = 0; i < segs.size(); i++) {
    splits[i].push_back(std::make_pair(0.0, segs[i].u));
    splits[i].push_back(std::make_pair(1.0, segs[i].v));
  }

  auto add_t_split = [&](size_t host_idx, const Vec2 &P, int pvid) {
    const RawSeg &hs = segs[host_idx];
    if (hs.u == pvid || hs.v == pvid) return;
    const Vec2 &A = vt.pts[(size_t)hs.u];
    const Vec2 &B = vt.pts[(size_t)hs.v];
    double rx = (double)B.x - (double)A.x;
    double ry = (double)B.y - (double)A.y;
    double len2 = rx * rx + ry * ry;
    if (len2 < 1e-9) return;
    double t = (((double)P.x - (double)A.x) * rx +
                ((double)P.y - (double)A.y) * ry) / len2;
    if (t <= 1e-4 || t >= 1.0 - 1e-4) return;
    double qx = (double)A.x + rx * t;
    double qy = (double)A.y + ry * t;
    double dx = (double)P.x - qx;
    double dy = (double)P.y - qy;
    if (dx * dx + dy * dy <=
        (double)kWallRoomSnapTol * (double)kWallRoomSnapTol) {
      splits[host_idx].push_back(std::make_pair(t, pvid));
    }
  };

  for (size_t i = 0; i < segs.size(); i++) {
    for (size_t j = i + 1; j < segs.size(); j++) {
      const Vec2 &A = vt.pts[(size_t)segs[i].u];
      const Vec2 &B = vt.pts[(size_t)segs[i].v];
      const Vec2 &C = vt.pts[(size_t)segs[j].u];
      const Vec2 &D = vt.pts[(size_t)segs[j].v];
      double rx = (double)B.x - (double)A.x;
      double ry = (double)B.y - (double)A.y;
      double sx = (double)D.x - (double)C.x;
      double sy = (double)D.y - (double)C.y;
      double rlen = std::sqrt(rx * rx + ry * ry);
      double slen = std::sqrt(sx * sx + sy * sy);
      if (rlen > 1e-9 && slen > 1e-9) {
        double denom = rx * sy - ry * sx;
        if (std::fabs(denom) > 1e-7 * rlen * slen) {
          double acx = (double)C.x - (double)A.x;
          double acy = (double)C.y - (double)A.y;
          double t = (acx * sy - acy * sx) / denom;
          double u = (acx * ry - acy * rx) / denom;
          if (t > 1e-5 && t < 1.0 - 1e-5 &&
              u > 1e-5 && u < 1.0 - 1e-5) {
            Vec2 q{ (float)((double)A.x + rx * t),
                    (float)((double)A.y + ry * t) };
            int qvid = vt.get(q, kWallRoomSnapTol);
            splits[i].push_back(std::make_pair(t, qvid));
            splits[j].push_back(std::make_pair(u, qvid));
          }
        }
      }
      add_t_split(i, vt.pts[(size_t)segs[j].u], segs[j].u);
      add_t_split(i, vt.pts[(size_t)segs[j].v], segs[j].v);
      add_t_split(j, vt.pts[(size_t)segs[i].u], segs[i].u);
      add_t_split(j, vt.pts[(size_t)segs[i].v], segs[i].v);
    }
  }

  std::vector<AtomicEdge> edges;
  std::set<std::pair<int, int>> edge_seen;
  for (size_t si = 0; si < segs.size(); si++) {
    const RawSeg &seg = segs[si];
    auto &sp = splits[si];
    std::sort(sp.begin(), sp.end(),
              [](const std::pair<double, int> &a,
                 const std::pair<double, int> &b) {
                if (std::fabs(a.first - b.first) > 1e-12) {
                  return a.first < b.first;
                }
                return a.second < b.second;
              });
    std::vector<std::pair<double, int>> uniq;
    uniq.reserve(sp.size());
    for (const auto &entry : sp) {
      double t = entry.first;
      if (t < 0.0) t = 0.0;
      if (t > 1.0) t = 1.0;
      if (!uniq.empty()) {
        if (uniq.back().second == entry.second) continue;
        if (std::fabs(uniq.back().first - t) < 1e-9) continue;
      }
      uniq.push_back(std::make_pair(t, entry.second));
    }
    if (uniq.size() < 2) continue;
    for (size_t k = 0; k + 1 < uniq.size(); k++) {
      double ta = uniq[k].first;
      double tb = uniq[k + 1].first;
      int va = uniq[k].second;
      int vb = uniq[k + 1].second;
      if (va == vb) continue;
      const Vec2 &pa = vt.pts[(size_t)va];
      const Vec2 &pb = vt.pts[(size_t)vb];
      double ddx = (double)pb.x - (double)pa.x;
      double ddy = (double)pb.y - (double)pa.y;
      if (ddx * ddx + ddy * ddy < 1e-8) continue;
      int a = std::min(va, vb);
      int b = std::max(va, vb);
      auto key = std::make_pair(a, b);
      EdgeCurve ec;
      if (seg.is_arc) {
        ec.active = true;
        ec.wall_uid = seg.wall_uid;
        float ga = seg.t_lo + (seg.t_hi - seg.t_lo) * (float)ta;
        float gb = seg.t_lo + (seg.t_hi - seg.t_lo) * (float)tb;
        if (va == a) {
          ec.t_a = ga;
          ec.t_b = gb;
        } else {
          ec.t_a = gb;
          ec.t_b = ga;
        }
        ec.cx = seg.cx;
        ec.cy = seg.cy;
      }
      if (edge_seen.insert(key).second) {
        AtomicEdge ae;
        ae.a = a;
        ae.b = b;
        ae.curve = ec;
        add_unique_uid(ae.wall_uids, seg.wall_uid);
        edges.push_back(std::move(ae));
      } else {
        for (auto &ae : edges) {
          if (ae.a == a && ae.b == b) {
            add_unique_uid(ae.wall_uids, seg.wall_uid);
            if (ec.active && !ae.curve.active) {
              ae.curve = ec;
            }
            break;
          }
        }
      }
    }
  }
  if (edges.empty()) return false;

  /* Iterative Tarjan bridge finding on the undirected multigraph. */
  size_t V = vt.pts.size();
  size_t E = edges.size();
  struct AdjEdge {
    int to;
    int eid;
  };
  std::vector<std::vector<AdjEdge>> adj(V);
  for (size_t ei = 0; ei < E; ei++) {
    int a = edges[ei].a;
    int b = edges[ei].b;
    adj[(size_t)a].push_back(AdjEdge{ b, (int)ei });
    adj[(size_t)b].push_back(AdjEdge{ a, (int)ei });
  }
  std::vector<int> tin(V, -1);
  std::vector<int> low(V, 0);
  std::vector<int> parent_edge(V, -1);
  std::vector<int> parent_vert(V, -1);
  std::vector<size_t> iter(V, 0);
  std::vector<char> is_bridge(E, 0);
  int timer = 0;
  for (size_t root = 0; root < V; root++) {
    if (tin[root] != -1) continue;
    if (adj[root].empty()) continue;
    tin[root] = low[root] = timer++;
    std::vector<int> stack;
    stack.push_back((int)root);
    while (!stack.empty()) {
      int v = stack.back();
      if (iter[(size_t)v] < adj[(size_t)v].size()) {
        AdjEdge ae = adj[(size_t)v][iter[(size_t)v]++];
        if (ae.eid == parent_edge[(size_t)v]) continue;
        if (tin[(size_t)ae.to] == -1) {
          parent_edge[(size_t)ae.to] = ae.eid;
          parent_vert[(size_t)ae.to] = v;
          tin[(size_t)ae.to] = low[(size_t)ae.to] = timer++;
          stack.push_back(ae.to);
        } else {
          int to = ae.to;
          if (tin[(size_t)to] < low[(size_t)v]) {
            low[(size_t)v] = tin[(size_t)to];
          }
        }
      } else {
        stack.pop_back();
        int p = parent_vert[(size_t)v];
        if (p >= 0) {
          if (low[(size_t)v] < low[(size_t)p]) {
            low[(size_t)p] = low[(size_t)v];
          }
          if (low[(size_t)v] > tin[(size_t)p]) {
            is_bridge[(size_t)parent_edge[(size_t)v]] = 1;
          }
        }
      }
    }
  }

  std::vector<AtomicEdge> kedges;
  kedges.reserve(E);
  for (size_t ei = 0; ei < E; ei++) {
    if (!is_bridge[ei]) kedges.push_back(edges[ei]);
  }
  if (kedges.empty()) return false;

  size_t K = kedges.size();
  std::vector<int> h_from(2 * K), h_to(2 * K);
  std::vector<std::vector<int>> out_half(V);
  for (size_t ki = 0; ki < K; ki++) {
    int a = kedges[ki].a;
    int b = kedges[ki].b;
    int h0 = (int)(2 * ki);
    int h1 = h0 + 1;
    h_from[(size_t)h0] = a;
    h_to[(size_t)h0] = b;
    h_from[(size_t)h1] = b;
    h_to[(size_t)h1] = a;
    out_half[(size_t)a].push_back(h0);
    out_half[(size_t)b].push_back(h1);
  }
  for (size_t v = 0; v < V; v++) {
    auto &lst = out_half[v];
    std::sort(lst.begin(), lst.end(), [&](int h1, int h2) {
      Vec2 d1{ vt.pts[(size_t)h_to[(size_t)h1]].x -
                   vt.pts[(size_t)h_from[(size_t)h1]].x,
               vt.pts[(size_t)h_to[(size_t)h1]].y -
                   vt.pts[(size_t)h_from[(size_t)h1]].y };
      Vec2 d2{ vt.pts[(size_t)h_to[(size_t)h2]].x -
                   vt.pts[(size_t)h_from[(size_t)h2]].x,
               vt.pts[(size_t)h_to[(size_t)h2]].y -
                   vt.pts[(size_t)h_from[(size_t)h2]].y };
      double a1 = std::atan2((double)d1.y, (double)d1.x);
      double a2 = std::atan2((double)d2.y, (double)d2.x);
      if (std::fabs(a1 - a2) > 1e-12) return a1 < a2;
      return h1 < h2;
    });
  }
  std::vector<int> pos_in_out(2 * K, -1);
  for (size_t v = 0; v < V; v++) {
    for (size_t i = 0; i < out_half[v].size(); i++) {
      pos_in_out[(size_t)out_half[v][i]] = (int)i;
    }
  }
  std::vector<int> next_half(2 * K, -1);
  for (size_t h = 0; h < 2 * K; h++) {
    int v = h_to[h];
    int twin = (int)(h ^ 1u);
    size_t deg = out_half[(size_t)v].size();
    if (deg == 0) continue;
    int pos = pos_in_out[(size_t)twin];
    int pred = (pos - 1 + (int)deg) % (int)deg;
    next_half[h] = out_half[(size_t)v][(size_t)pred];
  }

  /* Connected component ids on the bridge-pruned graph. */
  std::vector<int> comp(V, -1);
  int ncomp = 0;
  for (size_t start = 0; start < V; start++) {
    if (out_half[start].empty() || comp[start] != -1) continue;
    std::vector<int> stack;
    stack.push_back((int)start);
    comp[start] = ncomp;
    while (!stack.empty()) {
      int v = stack.back();
      stack.pop_back();
      for (int h : out_half[(size_t)v]) {
        int to = h_to[(size_t)h];
        if (comp[(size_t)to] == -1) {
          comp[(size_t)to] = ncomp;
          stack.push_back(to);
        }
      }
    }
    ncomp++;
  }

  std::vector<char> visited(2 * K, 0);
  std::vector<FaceCycle> cycles;
  for (size_t h0 = 0; h0 < 2 * K; h0++) {
    if (visited[h0]) continue;
    FaceCycle cyc;
    int cur = (int)h0;
    size_t guard = 0;
    bool ok = true;
    while (!visited[(size_t)cur]) {
      if (guard++ > 2 * K + 2) {
        ok = false;
        break;
      }
      visited[(size_t)cur] = 1;
      cyc.halfs.push_back(cur);
      int vf = h_from[(size_t)cur];
      cyc.verts.push_back(vf);
      cyc.pts.push_back(vt.pts[(size_t)vf]);
      cur = next_half[(size_t)cur];
      if (cur < 0) {
        ok = false;
        break;
      }
    }
    if (!ok || cur != (int)h0 || cyc.verts.size() < 3) continue;
    cyc.area = loop_signed_area(cyc.pts);
    cyc.comp = comp[(size_t)cyc.verts[0]];
    if (std::fabs(cyc.area) <= kMinFaceArea) continue;
    for (int h : cyc.halfs) {
      const AtomicEdge &ke = kedges[(size_t)(h / 2)];
      for (uint32_t u : ke.wall_uids) add_unique_uid(cyc.uids, u);
    }
    cycles.push_back(std::move(cyc));
  }
  if (cycles.empty()) return false;

  struct HoleCand {
    std::vector<Vec2> pts;
    std::vector<uint32_t> uids;
    double area = 0.0;
    int comp = -1;
  };
  std::vector<FaceCycle> pos_cycles;
  std::vector<HoleCand> hole_cands;
  for (auto &cyc : cycles) {
    if (cyc.area > kMinFaceArea) {
      pos_cycles.push_back(std::move(cyc));
    } else if (cyc.area < -kMinFaceArea) {
      HoleCand hc;
      hc.pts = std::move(cyc.pts);
      hc.uids = std::move(cyc.uids);
      hc.area = cyc.area;
      hc.comp = cyc.comp;
      simplify_loop(hc.pts);
      hole_cands.push_back(std::move(hc));
    }
  }
  if (pos_cycles.empty()) return false;

  std::vector<FaceBuild> builds;
  builds.reserve(pos_cycles.size());
  for (const auto &cyc : pos_cycles) {
    std::vector<HalfStep> hsteps;
    hsteps.reserve(cyc.halfs.size());
    for (int h : cyc.halfs) {
      HalfStep hs;
      hs.v_from = h_from[(size_t)h];
      hs.v_to = h_to[(size_t)h];
      const EdgeCurve &ec = kedges[(size_t)(h / 2)].curve;
      if (ec.active) {
        int vf = hs.v_from;
        hs.arc = true;
        hs.wall_uid = ec.wall_uid;
        if (vf == kedges[(size_t)(h / 2)].a) {
          hs.t_from = ec.t_a;
          hs.t_to = ec.t_b;
        } else {
          hs.t_from = ec.t_b;
          hs.t_to = ec.t_a;
        }
        hs.cx = ec.cx;
        hs.cy = ec.cy;
      }
      hsteps.push_back(hs);
    }
    std::vector<OutStep> steps;
    build_face_polygon(cyc, hsteps, steps);
    bool any_curve_step = false;
    for (const auto &st : steps) {
      if (st.curve) any_curve_step = true;
    }
    if (steps.size() < 2) continue;
    if (steps.size() == 2 && !any_curve_step) continue;
    FaceBuild fb;
    fb.outer_area = cyc.area;
    fb.comp = cyc.comp;
    fb.face.boundary_uids = cyc.uids;
    size_t sn = steps.size();
    fb.face.poly.reserve(sn);
    fb.face.poly_curves.reserve(sn);
    for (const auto &st : steps) {
      fb.face.poly.push_back(vt.pts[(size_t)st.v_from]);
      EdCurveCtrl ctrl;
      if (st.curve) {
        ctrl.active = true;
        ctrl.cx = st.cx;
        ctrl.cy = st.cy;
      }
      fb.face.poly_curves.push_back(ctrl);
    }
    /* Merge collinear consecutive straight edges. */
    bool changed = true;
    while (changed && fb.face.poly.size() > 3) {
      changed = false;
      size_t n = fb.face.poly.size();
      if (fb.face.poly_curves.size() < n) fb.face.poly_curves.resize(n);
      for (size_t i = 0; i < n; i++) {
        size_t prev = (i + n - 1) % n;
        size_t next = (i + 1) % n;
        if (i < fb.face.poly_curves.size() &&
            fb.face.poly_curves[i].active) {
          continue;
        }
        if (prev < fb.face.poly_curves.size() &&
            fb.face.poly_curves[prev].active) {
          continue;
        }
        const Vec2 &a = fb.face.poly[prev];
        const Vec2 &b = fb.face.poly[i];
        const Vec2 &c = fb.face.poly[next];
        double abx = (double)b.x - (double)a.x;
        double aby = (double)b.y - (double)a.y;
        double bcx = (double)c.x - (double)b.x;
        double bcy = (double)c.y - (double)b.y;
        double lab = std::sqrt(abx * abx + aby * aby);
        double lbc = std::sqrt(bcx * bcx + bcy * bcy);
        if (lab < 1e-6 || lbc < 1e-6) {
          fb.face.poly.erase(fb.face.poly.begin() + (long)i);
          if (i < fb.face.poly_curves.size()) {
            fb.face.poly_curves.erase(fb.face.poly_curves.begin() + (long)i);
          }
          changed = true;
          break;
        }
        double cr = abx * bcy - aby * bcx;
        double dt = abx * bcx + aby * bcy;
        if (std::fabs(cr) <= 1e-2 * lab * lbc && dt > 0.0) {
          fb.face.poly.erase(fb.face.poly.begin() + (long)i);
          if (i < fb.face.poly_curves.size()) {
            fb.face.poly_curves.erase(fb.face.poly_curves.begin() + (long)i);
          }
          changed = true;
          break;
        }
      }
    }
    if (fb.face.poly.size() < 2) continue;
    if (fb.face.poly.size() == 2) {
      bool any_curve = false;
      for (const auto &c : fb.face.poly_curves) {
        if (c.active) any_curve = true;
      }
      if (!any_curve) continue;
    }
    fb.face.poly_curves.resize(fb.face.poly.size());
    builds.push_back(std::move(fb));
  }
  if (builds.empty()) return false;

  /* Assign negative outer loops as holes to the smallest enclosing face. */
  for (const auto &hc : hole_cands) {
    if (hc.pts.size() < 3) continue;
    Vec2 sample = hc.pts[0];
    int best = -1;
    double best_area = 1e30;
    for (size_t bi = 0; bi < builds.size(); bi++) {
      const FaceBuild &fb = builds[bi];
      if (fb.comp == hc.comp) continue;
      if (fb.outer_area >= best_area) continue;
      if (!point_in_loop(fb.face.poly, sample.x, sample.y)) continue;
      best_area = fb.outer_area;
      best = (int)bi;
    }
    if (best >= 0) {
      builds[(size_t)best].face.holes.push_back(hc.pts);
      builds[(size_t)best].hole_areas.push_back(std::fabs(hc.area));
      for (uint32_t u : hc.uids) {
        add_unique_uid(builds[(size_t)best].face.boundary_uids, u);
      }
    }
  }

  std::vector<FaceBuild> filtered;
  filtered.reserve(builds.size());
  for (auto &fb : builds) {
    double net = fb.outer_area;
    for (double ha : fb.hole_areas) net -= ha;
    if (net < kMinFaceArea) continue;
    fb.face.area = net;
    filtered.push_back(std::move(fb));
  }
  if (filtered.empty()) return false;
  std::sort(filtered.begin(), filtered.end(),
            [](const FaceBuild &a, const FaceBuild &b) {
              if (std::fabs(a.outer_area - b.outer_area) > 1e-6) {
                return a.outer_area > b.outer_area;
              }
              return a.face.poly.size() < b.face.poly.size();
            });
  out_faces.reserve(filtered.size());
  for (auto &fb : filtered) out_faces.push_back(std::move(fb.face));
  return !out_faces.empty();
}

} /* namespace ed_wall_room_detail */

static inline bool ed_detect_wall_faces(const EdProject &proj, int floor,
                                        std::vector<EdWallFace> &out_faces) {
  return ed_wall_room_detail::build_wall_faces(proj, floor, out_faces);
}

static inline bool ed_sync_wall_rooms(
    EdProject &proj, int floor, const EdWallRoomDefaults &defaults,
    EdWallRoomSyncStats *stats = nullptr,
    const std::vector<uint32_t> *touched_uids = nullptr) {
  using namespace ed_poly_detail;
  using namespace ed_wall_room_detail;
  if (stats) *stats = EdWallRoomSyncStats{};
  std::vector<EdWallFace> faces;
  ed_detect_wall_faces(proj, floor, faces);

  std::vector<const EdRoom *> manual_rooms;
  for (const auto &r : proj.rooms) {
    if (r.floor == floor && !r.from_walls) manual_rooms.push_back(&r);
  }

  std::vector<Vec2> samples;
  std::vector<EdWallFace> candidates;
  candidates.reserve(faces.size());
  for (auto &face : faces) {
    if (!manual_rooms.empty()) {
      collect_face_samples(face, samples);
      int covered = 0;
      int count = 0;
      for (size_t si = 0; si < samples.size(); si++) {
        bool inside_any = false;
        for (const EdRoom *mr : manual_rooms) {
          if (ed_room_contains(*mr, samples[si].x, samples[si].y)) {
            inside_any = true;
            break;
          }
        }
        if (inside_any) covered++;
        count++;
      }
      if (count > 0 && covered * 100 >= count * 60) continue;
    }
    candidates.push_back(std::move(face));
  }

  std::vector<uint32_t> old_uids;
  std::vector<const EdRoom *> old_refs;
  for (const auto &r : proj.rooms) {
    if (r.floor == floor && r.from_walls) {
      old_uids.push_back(r.uid);
      old_refs.push_back(&r);
    }
  }
  size_t nf = candidates.size();
  size_t no = old_uids.size();

  struct MatchCand {
    double overlap;
    size_t face_idx;
    size_t room_idx;
  };
  std::vector<MatchCand> match_cands;
  if (nf > 0 && no > 0) {
    std::vector<std::vector<Vec2>> face_samples(nf);
    std::vector<std::vector<Vec2>> face_flats(nf);
    for (size_t fi = 0; fi < nf; fi++) {
      collect_face_samples(candidates[fi], face_samples[fi]);
      face_flats[fi] = flatten_face_outer(candidates[fi], 12);
    }
    std::vector<std::vector<Vec2>> old_samples(no);
    std::vector<double> old_areas(no, 0.0);
    for (size_t ri = 0; ri < no; ri++) {
      EdWallFace of;
      of.poly = old_refs[ri]->poly;
      of.holes = old_refs[ri]->holes;
      of.poly_curves = old_refs[ri]->poly_curves;
      collect_face_samples(of, old_samples[ri]);
      double area = std::fabs(loop_signed_area(of.poly));
      for (const auto &h : of.holes) {
        area -= std::fabs(loop_signed_area(h));
      }
      old_areas[ri] = area > 0.0 ? area : 0.0;
    }
    for (size_t fi = 0; fi < nf; fi++) {
      for (size_t ri = 0; ri < no; ri++) {
        const EdRoom *old = old_refs[ri];
        int face_hits = 0;
        for (const auto &pt : face_samples[fi]) {
          if (ed_room_contains(*old, pt.x, pt.y)) face_hits++;
        }
        double s1 = 0.0;
        if (!face_samples[fi].empty()) {
          s1 = candidates[fi].area * (double)face_hits /
               (double)face_samples[fi].size();
        }
        int old_hits = 0;
        for (const auto &pt : old_samples[ri]) {
          if (face_contains(candidates[fi], face_flats[fi], pt.x, pt.y)) {
            old_hits++;
          }
        }
        double s2 = 0.0;
        if (!old_samples[ri].empty()) {
          s2 = old_areas[ri] * (double)old_hits /
               (double)old_samples[ri].size();
        }
        double overlap = std::max(s1, s2);
        if (overlap > 1e-3) {
          match_cands.push_back(MatchCand{ overlap, fi, ri });
        }
      }
    }
  }
  std::sort(match_cands.begin(), match_cands.end(),
            [](const MatchCand &a, const MatchCand &b) {
              if (std::fabs(a.overlap - b.overlap) > 1e-6) {
                return a.overlap > b.overlap;
              }
              if (a.face_idx != b.face_idx) return a.face_idx < b.face_idx;
              return a.room_idx < b.room_idx;
            });
  std::vector<int> face_match(nf, -1);
  std::vector<int> room_match(no, -1);
  for (const auto &mc : match_cands) {
    if (face_match[mc.face_idx] != -1) continue;
    if (room_match[mc.room_idx] != -1) continue;
    face_match[mc.face_idx] = (int)mc.room_idx;
    room_match[mc.room_idx] = (int)mc.face_idx;
  }

  for (size_t fi = 0; fi < nf; fi++) {
    EdWallFace &face = candidates[fi];
    if (face_match[fi] >= 0) {
      uint32_t uid = old_uids[(size_t)face_match[fi]];
      EdRoom *room = nullptr;
      for (auto &r : proj.rooms) {
        if (r.uid == uid) {
          room = &r;
          break;
        }
      }
      if (room) {
        bool changed = false;
        const float tol = 1e-3f;
        if (!poly_near(room->poly, face.poly, tol)) changed = true;
        if (!holes_near(room->holes, face.holes, tol)) changed = true;
        if (!curves_near(room->poly_curves, face.poly_curves, tol)) {
          changed = true;
        }
        if (room->auto_walls) changed = true;
        room->poly = face.poly;
        room->holes = face.holes;
        room->poly_curves = face.poly_curves;
        room->auto_walls = false;
        if (!ed_room_contains(*room, room->label_x, room->label_y)) {
          Vec2 ip = face_interior_point(face);
          if (std::fabs(room->label_x - ip.x) > tol ||
              std::fabs(room->label_y - ip.y) > tol) {
            changed = true;
          }
          room->label_x = ip.x;
          room->label_y = ip.y;
        }
        if (changed && stats) stats->updated++;
      }
    } else {
      if (touched_uids) {
        bool touched = false;
        for (uint32_t u : face.boundary_uids) {
          if (std::find(touched_uids->begin(), touched_uids->end(), u) !=
              touched_uids->end()) {
            touched = true;
            break;
          }
        }
        if (!touched) continue;
      }
      EdRoom nr;
      nr.uid = proj.alloc_uid();
      nr.floor = floor;
      nr.name = "Room " + std::to_string(proj.rooms.size() + 1);
      nr.label = nr.name;
      Vec2 ip = face_interior_point(face);
      nr.label_x = ip.x;
      nr.label_y = ip.y;
      nr.label_size = defaults.label_size > 0.5f
                          ? defaults.label_size
                          : ED_DEFAULT_ROOM_LABEL_SIZE;
      nr.initially_revealed = defaults.initially_revealed;
      nr.initially_outlined = defaults.initially_outlined;
      nr.reveal_section = defaults.reveal_section;
      nr.reveal_order = defaults.reveal_order;
      nr.outline_only = defaults.outline_only;
      nr.color_mode = defaults.color_mode;
      nr.auto_walls = false;
      nr.from_walls = true;
      nr.poly = face.poly;
      nr.holes = face.holes;
      nr.poly_curves = face.poly_curves;
      uint32_t nu = nr.uid;
      proj.rooms.push_back(std::move(nr));
      if (stats) {
        stats->created++;
        stats->created_uids.push_back(nu);
      }
    }
  }

  std::vector<uint32_t> removed_uids;
  for (size_t ri = 0; ri < no; ri++) {
    if (room_match[ri] == -1) removed_uids.push_back(old_uids[ri]);
  }
  if (!removed_uids.empty()) {
    for (uint32_t ruid : removed_uids) {
      proj.rooms.erase(
          std::remove_if(proj.rooms.begin(), proj.rooms.end(),
                         [&](const EdRoom &r) { return r.uid == ruid; }),
          proj.rooms.end());
      for (size_t li = 0; li < proj.links.size();) {
        const EdLink &l = proj.links[li];
        if (l.uid == ruid || l.from_uid == ruid || l.to_uid == ruid) {
          proj.links.erase(proj.links.begin() + (long)li);
        } else {
          li++;
        }
      }
      if (stats) stats->removed++;
    }
  }
  if (stats) {
    return stats->created > 0 || stats->updated > 0 || stats->removed > 0;
  }
  return nf > 0 || !removed_uids.empty();
}

struct EdCloseOpenWallsResult {
  int caps_added = 0;
  int rooms_created = 0;
  int rooms_updated = 0;
  std::vector<uint32_t> cap_uids;
  std::vector<uint32_t> created_room_uids;
};

namespace ed_close_open_detail {

using namespace ed_poly_detail;

static inline bool cap_near_pt(const Vec2 &a, const Vec2 &b) {
  return std::fabs(a.x - b.x) <= 1e-3f && std::fabs(a.y - b.y) <= 1e-3f;
}

static inline bool cap_proper_cross(const Vec2 &a, const Vec2 &b,
                                    const Vec2 &c, const Vec2 &d) {
  double abx = (double)b.x - (double)a.x;
  double aby = (double)b.y - (double)a.y;
  double cdx = (double)d.x - (double)c.x;
  double cdy = (double)d.y - (double)c.y;
  double lab = std::sqrt(abx * abx + aby * aby);
  double lcd = std::sqrt(cdx * cdx + cdy * cdy);
  if (lab < 1e-9 || lcd < 1e-9) return false;
  double den = abx * cdy - aby * cdx;
  if (std::fabs(den) <= 1e-9 * lab * lcd) return false;
  double acx = (double)c.x - (double)a.x;
  double acy = (double)c.y - (double)a.y;
  double t = (acx * cdy - acy * cdx) / den;
  double u = (acx * aby - acy * abx) / den;
  const double eps = 1e-5;
  return t > eps && t < 1.0 - eps && u > eps && u < 1.0 - eps;
}

static inline bool cap_point_on_seg(const Vec2 &p, const Vec2 &a,
                                    const Vec2 &b, double eps) {
  return (double)point_seg_dist2(p, a, b) <= eps * eps;
}

static inline bool cap_collinear_overlap(const Vec2 &a, const Vec2 &b,
                                         const Vec2 &c, const Vec2 &d) {
  double abx = (double)b.x - (double)a.x;
  double aby = (double)b.y - (double)a.y;
  double cdx = (double)d.x - (double)c.x;
  double cdy = (double)d.y - (double)c.y;
  double lab = std::sqrt(abx * abx + aby * aby);
  double lcd = std::sqrt(cdx * cdx + cdy * cdy);
  if (lab < 1e-9 || lcd < 1e-9) return false;
  const double line_eps = 0.1;
  double dc = std::fabs(((double)c.x - (double)a.x) * aby -
                        ((double)c.y - (double)a.y) * abx) / lab;
  double dd = std::fabs(((double)d.x - (double)a.x) * aby -
                        ((double)d.y - (double)a.y) * abx) / lab;
  double da = std::fabs(((double)a.x - (double)c.x) * cdy -
                        ((double)a.y - (double)c.y) * cdx) / lcd;
  double db = std::fabs(((double)b.x - (double)c.x) * cdy -
                        ((double)b.y - (double)c.y) * cdx) / lcd;
  if (dc > line_eps || dd > line_eps || da > line_eps ||
      db > line_eps) {
    return false;
  }
  double t0 = ((double)c.x - (double)a.x) * abx / (lab * lab) +
              ((double)c.y - (double)a.y) * aby / (lab * lab);
  double t1 = ((double)d.x - (double)a.x) * abx / (lab * lab) +
              ((double)d.y - (double)a.y) * aby / (lab * lab);
  double tmin = std::min(t0, t1);
  double tmax = std::max(t0, t1);
  double lo = std::max(0.0, tmin);
  double hi = std::min(1.0, tmax);
  double overlap_len = (hi - lo) * lab;
  return overlap_len > 0.05;
}

static inline bool cap_conflicts_wall_segment(
    const Vec2 &a, const Vec2 &b, const Vec2 &p, const Vec2 &q) {
  if (cap_proper_cross(a, b, p, q)) return true;
  if (cap_collinear_overlap(a, b, p, q)) return true;
  const double touch_eps = 1e-2;
  bool near_ap = cap_near_pt(a, p);
  bool near_aq = cap_near_pt(a, q);
  bool near_bp = cap_near_pt(b, p);
  bool near_bq = cap_near_pt(b, q);
  if (cap_point_on_seg(a, p, q, touch_eps) && !near_ap && !near_aq) {
    return true;
  }
  if (cap_point_on_seg(b, p, q, touch_eps) && !near_bp && !near_bq) {
    return true;
  }
  if (cap_point_on_seg(p, a, b, touch_eps) && !near_ap && !near_bp) {
    return true;
  }
  if (cap_point_on_seg(q, a, b, touch_eps) && !near_aq && !near_bq) {
    return true;
  }
  return false;
}

static inline bool cap_segments_conflict(const Vec2 &a, const Vec2 &b,
                                         const Vec2 &c, const Vec2 &d) {
  if (cap_proper_cross(a, b, c, d)) return true;
  if (cap_collinear_overlap(a, b, c, d)) return true;
  const double touch_eps = 1e-2;
  if (cap_point_on_seg(a, c, d, touch_eps)) return true;
  if (cap_point_on_seg(b, c, d, touch_eps)) return true;
  if (cap_point_on_seg(c, a, b, touch_eps)) return true;
  if (cap_point_on_seg(d, a, b, touch_eps)) return true;
  return false;
}

} /* namespace ed_close_open_detail */

static inline bool ed_close_open_wall_shape(
    EdProject &proj, int floor, const std::vector<uint32_t> &wall_uids,
    const EdWallRoomDefaults &defaults,
    EdCloseOpenWallsResult *out = nullptr) {
  using namespace ed_poly_detail;
  using namespace ed_wall_room_detail;
  using namespace ed_close_open_detail;
  EdCloseOpenWallsResult res;
  if (out) *out = res;

  /* Collect selected structural (non-decor) walls on this floor. */
  std::vector<uint32_t> selected_uids;
  for (uint32_t uid : wall_uids) {
    if (uid == 0) continue;
    if (std::find(selected_uids.begin(), selected_uids.end(), uid) !=
        selected_uids.end()) {
      continue;
    }
    const EdWall *found = nullptr;
    for (const auto &w : proj.walls) {
      if (w.uid == uid && w.floor == floor && w.kind != EWALL_DECOR) {
        found = &w;
        break;
      }
    }
    if (found) selected_uids.push_back(uid);
  }
  if (selected_uids.empty()) {
    if (out) *out = res;
    return false;
  }

  /* Build the vertex graph of selected wall geometry. Arc walls are
   * flattened into the same quadratic segments used by face detection. */
  VTable vt;
  struct RawWallSeg {
    int u = 0;
    int v = 0;
  };
  std::vector<RawWallSeg> raw;
  auto add_raw = [&](const Vec2 &p0, const Vec2 &p1) {
    int u = vt.get(p0, kWallRoomSnapTol);
    int v = vt.get(p1, kWallRoomSnapTol);
    if (u == v) return;
    RawWallSeg s;
    s.u = u;
    s.v = v;
    raw.push_back(s);
  };
  for (const auto &w : proj.walls) {
    if (w.floor != floor || w.kind == EWALL_DECOR) continue;
    if (std::find(selected_uids.begin(), selected_uids.end(), w.uid) ==
        selected_uids.end()) {
      continue;
    }
    Vec2 p0{ w.x0, w.y0 };
    Vec2 p1{ w.x1, w.y1 };
    if (w.kind == EWALL_ARC) {
      Vec2 c{ w.cx, w.cy };
      Vec2 prev = p0;
      for (int i = 0; i < kArcSegs; i++) {
        double t = (double)(i + 1) / (double)kArcSegs;
        Vec2 q = quad_point(p0, c, p1, t);
        add_raw(prev, q);
        prev = q;
      }
    } else {
      add_raw(p0, p1);
    }
  }
  if (raw.empty()) {
    if (out) *out = res;
    return false;
  }

  /* Split raw segments at proper crossings and T-junction endpoints. */
  std::vector<std::vector<std::pair<double, int>>> splits(raw.size());
  for (size_t i = 0; i < raw.size(); i++) {
    splits[i].push_back(std::make_pair(0.0, raw[i].u));
    splits[i].push_back(std::make_pair(1.0, raw[i].v));
  }
  auto add_t_split = [&](size_t host_idx, const Vec2 &p, int pvid) {
    const RawWallSeg &hs = raw[host_idx];
    if (hs.u == pvid || hs.v == pvid) return;
    Vec2 a = vt.pts[(size_t)hs.u];
    Vec2 b = vt.pts[(size_t)hs.v];
    double rx = (double)b.x - (double)a.x;
    double ry = (double)b.y - (double)a.y;
    double len2 = rx * rx + ry * ry;
    if (len2 < 1e-9) return;
    double t = (((double)p.x - (double)a.x) * rx +
                ((double)p.y - (double)a.y) * ry) / len2;
    if (t <= 1e-4 || t >= 1.0 - 1e-4) return;
    double qx = (double)a.x + rx * t;
    double qy = (double)a.y + ry * t;
    double dx = (double)p.x - qx;
    double dy = (double)p.y - qy;
    if (dx * dx + dy * dy <=
        (double)kWallRoomSnapTol * (double)kWallRoomSnapTol) {
      splits[host_idx].push_back(std::make_pair(t, pvid));
    }
  };
  for (size_t i = 0; i < raw.size(); i++) {
    for (size_t j = i + 1; j < raw.size(); j++) {
      Vec2 a = vt.pts[(size_t)raw[i].u];
      Vec2 b = vt.pts[(size_t)raw[i].v];
      Vec2 c = vt.pts[(size_t)raw[j].u];
      Vec2 d = vt.pts[(size_t)raw[j].v];
      double rx = (double)b.x - (double)a.x;
      double ry = (double)b.y - (double)a.y;
      double sx = (double)d.x - (double)c.x;
      double sy = (double)d.y - (double)c.y;
      double rlen = std::sqrt(rx * rx + ry * ry);
      double slen = std::sqrt(sx * sx + sy * sy);
      if (rlen > 1e-9 && slen > 1e-9) {
        double denom = rx * sy - ry * sx;
        if (std::fabs(denom) > 1e-7 * rlen * slen) {
          double acx = (double)c.x - (double)a.x;
          double acy = (double)c.y - (double)a.y;
          double t = (acx * sy - acy * sx) / denom;
          double u = (acx * ry - acy * rx) / denom;
          if (t > 1e-5 && t < 1.0 - 1e-5 &&
              u > 1e-5 && u < 1.0 - 1e-5) {
            Vec2 q{ (float)((double)a.x + rx * t),
                    (float)((double)a.y + ry * t) };
            int qvid = vt.get(q, kWallRoomSnapTol);
            splits[i].push_back(std::make_pair(t, qvid));
            splits[j].push_back(std::make_pair(u, qvid));
          }
        }
      }
      add_t_split(i, c, raw[j].u);
      add_t_split(i, d, raw[j].v);
      add_t_split(j, a, raw[i].u);
      add_t_split(j, b, raw[i].v);
    }
  }

  /* Deduplicate atomic segments and compute vertex degrees. */
  std::vector<std::pair<int, int>> edges;
  std::set<std::pair<int, int>> edge_seen;
  for (size_t si = 0; si < raw.size(); si++) {
    auto &sp = splits[si];
    std::sort(sp.begin(), sp.end(),
              [](const std::pair<double, int> &a,
                 const std::pair<double, int> &b) {
                if (std::fabs(a.first - b.first) > 1e-12) {
                  return a.first < b.first;
                }
                return a.second < b.second;
              });
    std::vector<std::pair<double, int>> uniq;
    uniq.reserve(sp.size());
    for (const auto &entry : sp) {
      double t = entry.first;
      if (t < 0.0) t = 0.0;
      if (t > 1.0) t = 1.0;
      if (!uniq.empty()) {
        if (uniq.back().second == entry.second) continue;
        if (std::fabs(uniq.back().first - t) < 1e-9) continue;
      }
      uniq.push_back(std::make_pair(t, entry.second));
    }
    if (uniq.size() < 2) continue;
    for (size_t k = 0; k + 1 < uniq.size(); k++) {
      int va = uniq[k].second;
      int vb = uniq[k + 1].second;
      if (va == vb) continue;
      const Vec2 &pa = vt.pts[(size_t)va];
      const Vec2 &pb = vt.pts[(size_t)vb];
      double dx = (double)pb.x - (double)pa.x;
      double dy = (double)pb.y - (double)pa.y;
      if (dx * dx + dy * dy < 1e-8) continue;
      int a = std::min(va, vb);
      int b = std::max(va, vb);
      if (edge_seen.insert(std::make_pair(a, b)).second) {
        edges.push_back(std::make_pair(a, b));
      }
    }
  }
  if (edges.empty()) {
    if (out) *out = res;
    return false;
  }
  std::vector<int> degree(vt.pts.size(), 0);
  for (const auto &e : edges) {
    degree[(size_t)e.first]++;
    degree[(size_t)e.second]++;
  }
  std::vector<int> open_vids;
  for (size_t v = 0; v < vt.pts.size(); v++) {
    if (degree[v] == 1) open_vids.push_back((int)v);
  }

  /* Already closed: just sync rooms for the selected walls. */
  if (open_vids.empty()) {
    EdWallRoomSyncStats stats;
    std::vector<uint32_t> touched = selected_uids;
    ed_sync_wall_rooms(proj, floor, defaults, &stats, &touched);
    res.rooms_created = stats.created;
    res.rooms_updated = stats.updated;
    res.created_room_uids = stats.created_uids;
    if (out) *out = res;
    return res.rooms_created > 0 || res.rooms_updated > 0;
  }
  int n = (int)open_vids.size();
  if (n < 2 || (n % 2) != 0) {
    if (out) *out = res;
    return false;
  }

  std::vector<Vec2> open_pts;
  open_pts.reserve((size_t)n);
  for (int vid : open_vids) open_pts.push_back(vt.pts[(size_t)vid]);

  std::vector<std::vector<char>> valid((size_t)n,
                                       std::vector<char>((size_t)n, 0));
  std::vector<std::vector<double>> cap_len(
      (size_t)n, std::vector<double>((size_t)n, 0.0));
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      Vec2 a = open_pts[(size_t)i];
      Vec2 b = open_pts[(size_t)j];
      double dx = (double)b.x - (double)a.x;
      double dy = (double)b.y - (double)a.y;
      double len = std::sqrt(dx * dx + dy * dy);
      if (len <= 1e-3) continue;
      bool ok = true;
      for (const auto &rs : raw) {
        Vec2 p = vt.pts[(size_t)rs.u];
        Vec2 q = vt.pts[(size_t)rs.v];
        if (cap_conflicts_wall_segment(a, b, p, q)) {
          ok = false;
          break;
        }
      }
      if (!ok) continue;
      valid[(size_t)i][(size_t)j] = 1;
      valid[(size_t)j][(size_t)i] = 1;
      cap_len[(size_t)i][(size_t)j] = len;
      cap_len[(size_t)j][(size_t)i] = len;
    }
  }

  std::vector<int> best_mate((size_t)n, -1);
  if (n <= 12) {
    std::vector<int> cur_mate((size_t)n, -1);
    bool found = false;
    double best_total = 1e300;
    auto dfs = [&](auto &&self, int matched, double total) -> void {
      if (found && total >= best_total - 1e-9) return;
      if (matched == n) {
        if (!found || total < best_total) {
          found = true;
          best_total = total;
          best_mate = cur_mate;
        }
        return;
      }
      int i = 0;
      while (i < n && cur_mate[(size_t)i] != -1) i++;
      if (i >= n) return;
      for (int j = i + 1; j < n; j++) {
        if (cur_mate[(size_t)j] != -1) continue;
        if (!valid[(size_t)i][(size_t)j]) continue;
        Vec2 a = open_pts[(size_t)i];
        Vec2 b = open_pts[(size_t)j];
        bool crossing = false;
        for (int k = 0; k < i && !crossing; k++) {
          int m = cur_mate[(size_t)k];
          if (m <= k) continue;
          Vec2 c = open_pts[(size_t)k];
          Vec2 d = open_pts[(size_t)m];
          if (cap_segments_conflict(a, b, c, d)) crossing = true;
        }
        if (crossing) continue;
        cur_mate[(size_t)i] = j;
        cur_mate[(size_t)j] = i;
        self(self, matched + 2,
             total + cap_len[(size_t)i][(size_t)j]);
        cur_mate[(size_t)i] = -1;
        cur_mate[(size_t)j] = -1;
      }
    };
    dfs(dfs, 0, 0.0);
    if (!found) {
      if (out) *out = res;
      return false;
    }
  } else {
    std::vector<std::pair<double, std::pair<int, int>>> cands;
    for (int i = 0; i < n; i++) {
      for (int j = i + 1; j < n; j++) {
        if (!valid[(size_t)i][(size_t)j]) continue;
        cands.push_back(std::make_pair(
            cap_len[(size_t)i][(size_t)j], std::make_pair(i, j)));
      }
    }
    std::sort(cands.begin(), cands.end(),
              [](const std::pair<double, std::pair<int, int>> &a,
                 const std::pair<double, std::pair<int, int>> &b) {
                if (std::fabs(a.first - b.first) > 1e-9) {
                  return a.first < b.first;
                }
                if (a.second.first != b.second.first) {
                  return a.second.first < b.second.first;
                }
                return a.second.second < b.second.second;
              });
    std::vector<std::pair<int, int>> chosen;
    for (const auto &cand : cands) {
      int i = cand.second.first;
      int j = cand.second.second;
      if (best_mate[(size_t)i] != -1 || best_mate[(size_t)j] != -1) {
        continue;
      }
      Vec2 a = open_pts[(size_t)i];
      Vec2 b = open_pts[(size_t)j];
      bool crossing = false;
      for (const auto &ch : chosen) {
        Vec2 c = open_pts[(size_t)ch.first];
        Vec2 d = open_pts[(size_t)ch.second];
        if (cap_segments_conflict(a, b, c, d)) {
          crossing = true;
          break;
        }
      }
      if (crossing) continue;
      best_mate[(size_t)i] = j;
      best_mate[(size_t)j] = i;
      chosen.push_back(std::make_pair(i, j));
    }
    for (int i = 0; i < n; i++) {
      if (best_mate[(size_t)i] == -1) {
        if (out) *out = res;
        return false;
      }
    }
  }

  for (int i = 0; i < n; i++) {
    int j = best_mate[(size_t)i];
    if (j < i) continue;
    Vec2 a = open_pts[(size_t)i];
    Vec2 b = open_pts[(size_t)j];
    EdWall cap;
    cap.uid = proj.alloc_uid();
    cap.floor = floor;
    cap.x0 = a.x;
    cap.y0 = a.y;
    cap.x1 = b.x;
    cap.y1 = b.y;
    cap.cx = (a.x + b.x) * 0.5f;
    cap.cy = (a.y + b.y) * 0.5f;
    cap.kind = EWALL_OPEN;
    cap.cast_shadow = false;
    proj.walls.push_back(cap);
    res.cap_uids.push_back(cap.uid);
    res.caps_added++;
  }

  EdWallRoomSyncStats stats;
  std::vector<uint32_t> touched = res.cap_uids;
  for (uint32_t uid : selected_uids) {
    if (std::find(touched.begin(), touched.end(), uid) == touched.end()) {
      touched.push_back(uid);
    }
  }
  ed_sync_wall_rooms(proj, floor, defaults, &stats, &touched);
  res.rooms_created = stats.created;
  res.rooms_updated = stats.updated;
  res.created_room_uids = stats.created_uids;
  if (out) *out = res;
  return res.caps_added > 0 || res.rooms_created > 0 ||
         res.rooms_updated > 0;
}

static inline bool ed_union_rooms(const std::vector<const EdRoom *> &inputs,
                                  std::vector<EdUnionResult> &out_islands) {
  using namespace ed_poly_detail;
  out_islands.clear();
  if (inputs.empty()) return false;

  struct Geom {
    std::vector<Vec2> outer;
    std::vector<std::vector<Vec2>> holes;
  };
  std::vector<Geom> geoms;
  const double kAreaEps = 1e-3;
  for (const EdRoom *room : inputs) {
    if (!room || room->poly.size() < 3) continue;
    std::vector<Vec2> flat;
    ed_room_flatten_poly(*room, flat);
    if (flat.size() < 3) continue;
    double oa = signed_area(flat);
    if (std::fabs(oa) <= kAreaEps) continue;
    Geom g;
    g.outer = std::move(flat);
    if (oa < 0.0) std::reverse(g.outer.begin(), g.outer.end());
    for (const auto &hole : room->holes) {
      if (hole.size() < 3) continue;
      double ha = signed_area(hole);
      if (std::fabs(ha) <= kAreaEps) continue;
      std::vector<Vec2> h = hole;
      if (ha > 0.0) std::reverse(h.begin(), h.end());
      g.holes.push_back(std::move(h));
    }
    geoms.push_back(std::move(g));
  }
  if (geoms.empty()) return false;

  auto any_contains = [&](float x, float y) {
    for (const auto &g : geoms) {
      if (!point_in_poly_strict(g.outer, x, y)) continue;
      bool in_hole = false;
      for (const auto &h : g.holes) {
        if (point_in_poly_strict(h, x, y)) {
          in_hole = true;
          break;
        }
      }
      if (!in_hole) return true;
    }
    return false;
  };

  VTable vt;
  struct Seg {
    Vec2 a, b;
    std::vector<float> ts;
  };
  std::vector<Seg> segs;
  auto add_contour = [&](const std::vector<Vec2> &pts) {
    std::vector<int> ids;
    ids.reserve(pts.size());
    for (const auto &p : pts) {
      int id = vt.get(p);
      if (!ids.empty() && ids.back() == id) continue;
      ids.push_back(id);
    }
    if (ids.size() > 1 && ids.front() == ids.back()) ids.pop_back();
    if (ids.size() < 3) return;
    for (size_t i = 0; i < ids.size(); i++) {
      int ia = ids[i];
      int ib = ids[(i + 1) % ids.size()];
      if (ia == ib) continue;
      Vec2 a = vt.pts[(size_t)ia];
      Vec2 b = vt.pts[(size_t)ib];
      double dx = (double)b.x - (double)a.x;
      double dy = (double)b.y - (double)a.y;
      if (dx * dx + dy * dy < 1e-8) continue;
      Seg s;
      s.a = a;
      s.b = b;
      s.ts.push_back(0.0f);
      s.ts.push_back(1.0f);
      segs.push_back(std::move(s));
    }
  };
  for (const auto &g : geoms) {
    add_contour(g.outer);
    for (const auto &h : g.holes) add_contour(h);
  }
  if (segs.empty()) return false;

  /* Proper crossings between non-parallel segments. */
  for (size_t i = 0; i < segs.size(); i++) {
    for (size_t j = i + 1; j < segs.size(); j++) {
      const Seg &si = segs[i];
      const Seg &sj = segs[j];
      double rx = (double)si.b.x - (double)si.a.x;
      double ry = (double)si.b.y - (double)si.a.y;
      double sx = (double)sj.b.x - (double)sj.a.x;
      double sy = (double)sj.b.y - (double)sj.a.y;
      double denom = rx * sy - ry * sx;
      double rlen = std::sqrt(rx * rx + ry * ry);
      double slen = std::sqrt(sx * sx + sy * sy);
      if (rlen < 1e-9 || slen < 1e-9) continue;
      if (std::fabs(denom) <= 1e-7 * rlen * slen) continue;
      double acx = (double)sj.a.x - (double)si.a.x;
      double acy = (double)sj.a.y - (double)si.a.y;
      double t = (acx * sy - acy * sx) / denom;
      double u = (acx * ry - acy * rx) / denom;
      if (t > 1e-5 && t < 1.0 - 1e-5 && u > 1e-5 && u < 1.0 - 1e-5) {
        segs[i].ts.push_back((float)t);
        segs[j].ts.push_back((float)u);
      }
    }
  }

  /* Split at any segment endpoint lying on another segment interior. */
  for (size_t i = 0; i < segs.size(); i++) {
    Seg &si = segs[i];
    double rx = (double)si.b.x - (double)si.a.x;
    double ry = (double)si.b.y - (double)si.a.y;
    double r2 = rx * rx + ry * ry;
    if (r2 < 1e-12) continue;
    for (size_t j = 0; j < segs.size(); j++) {
      if (i == j) continue;
      Vec2 ends[2] = { segs[j].a, segs[j].b };
      for (int k = 0; k < 2; k++) {
        const Vec2 &p = ends[k];
        double t = (((double)p.x - (double)si.a.x) * rx +
                    ((double)p.y - (double)si.a.y) * ry) / r2;
        if (t <= 1e-5 || t >= 1.0 - 1e-5) continue;
        double qx = (double)si.a.x + rx * t;
        double qy = (double)si.a.y + ry * t;
        double dx = (double)p.x - qx;
        double dy = (double)p.y - qy;
        if (dx * dx + dy * dy <= 1e-6) {
          si.ts.push_back((float)t);
        }
      }
    }
  }

  /* Atomic undirected segments after canonical vertex snapping. */
  std::set<std::pair<int, int>> atomic_seen;
  std::vector<std::pair<int, int>> atomic;
  for (const Seg &s : segs) {
    std::vector<float> ts = s.ts;
    std::sort(ts.begin(), ts.end());
    std::vector<float> uniq;
    for (float t : ts) {
      if (t < 0.0f) t = 0.0f;
      if (t > 1.0f) t = 1.0f;
      if (uniq.empty() || t - uniq.back() > 1e-5f) uniq.push_back(t);
    }
    if (uniq.empty() || uniq.front() > 1e-5f) uniq.insert(uniq.begin(), 0.0f);
    if (uniq.back() < 1.0f - 1e-5f) uniq.push_back(1.0f);
    for (size_t k = 0; k + 1 < uniq.size(); k++) {
      if (uniq[k + 1] - uniq[k] < 1e-6f) continue;
      Vec2 p0 = lerp(s.a, s.b, (double)uniq[k]);
      Vec2 p1 = lerp(s.a, s.b, (double)uniq[k + 1]);
      int v0 = vt.get(p0);
      int v1 = vt.get(p1);
      if (v0 == v1) continue;
      int a = std::min(v0, v1);
      int b = std::max(v0, v1);
      if (atomic_seen.insert(std::make_pair(a, b)).second) {
        atomic.push_back(std::make_pair(a, b));
      }
    }
  }

  /* Classify each atomic segment by sampling both sides of its midpoint. */
  std::set<std::pair<int, int>> directed_seen;
  struct DEdge { int u, v; };
  std::vector<DEdge> kept;
  auto keep_edge = [&](int u, int v) {
    if (u == v) return;
    if (directed_seen.insert(std::make_pair(u, v)).second) {
      kept.push_back(DEdge{ u, v });
    }
  };
  for (const auto &e : atomic) {
    int u = e.first, v = e.second;
    Vec2 a = vt.pts[(size_t)u];
    Vec2 b = vt.pts[(size_t)v];
    double dx = (double)b.x - (double)a.x;
    double dy = (double)b.y - (double)a.y;
    double len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6) continue;
    double mx = ((double)a.x + (double)b.x) * 0.5;
    double my = ((double)a.y + (double)b.y) * 0.5;
    double nx = -dy / len;
    double ny = dx / len;
    double eps = len < 0.2 ? std::min(0.05, len * 0.25) : 0.05;
    bool in_left = any_contains((float)(mx + nx * eps),
                                (float)(my + ny * eps));
    bool in_right = any_contains((float)(mx - nx * eps),
                                 (float)(my - ny * eps));
    if (in_left && !in_right) keep_edge(u, v);
    else if (in_right && !in_left) keep_edge(v, u);
  }
  if (kept.empty()) return false;

  std::vector<std::vector<int>> outgoing(vt.pts.size());
  for (size_t i = 0; i < kept.size(); i++) {
    outgoing[(size_t)kept[i].u].push_back((int)i);
  }
  std::vector<char> used(kept.size(), 0);
  std::vector<std::vector<int>> loops;
  const double kTwoPi = 6.28318530717958647692;
  for (size_t e0 = 0; e0 < kept.size(); e0++) {
    if (used[e0]) continue;
    int start = kept[e0].u;
    int prev = kept[e0].u;
    int cur = kept[e0].v;
    used[e0] = 1;
    std::vector<int> loop;
    loop.push_back(start);
    bool ok = true;
    size_t guard = 0;
    while (cur != start) {
      if (++guard > kept.size() + 2) {
        ok = false;
        break;
      }
      loop.push_back(cur);
      Vec2 p_prev = vt.pts[(size_t)prev];
      Vec2 p_cur = vt.pts[(size_t)cur];
      double in_ang = std::atan2((double)p_cur.y - (double)p_prev.y,
                                 (double)p_cur.x - (double)p_prev.x);
      double rev_ang = in_ang + 3.14159265358979323846;
      int best_edge = -1;
      double best_cw = 1e30;
      for (int ei : outgoing[(size_t)cur]) {
        if (used[(size_t)ei]) continue;
        const DEdge &ed = kept[(size_t)ei];
        Vec2 p_next = vt.pts[(size_t)ed.v];
        double out_ang = std::atan2((double)p_next.y - (double)p_cur.y,
                                    (double)p_next.x - (double)p_cur.x);
        double cw = std::fmod(rev_ang - out_ang, kTwoPi);
        if (cw < 0.0) cw += kTwoPi;
        if (cw < best_cw - 1e-6) {
          best_cw = cw;
          best_edge = ei;
        }
      }
      if (best_edge < 0) {
        ok = false;
        break;
      }
      used[(size_t)best_edge] = 1;
      prev = cur;
      cur = kept[(size_t)best_edge].v;
    }
    if (ok && loop.size() >= 3) loops.push_back(std::move(loop));
  }

  /* Collinear simplification. */
  for (auto &lp : loops) {
    bool changed = true;
    while (changed && lp.size() > 3) {
      changed = false;
      for (size_t i = 0; i < lp.size() && lp.size() > 3; i++) {
        size_t n = lp.size();
        const Vec2 &a = vt.pts[(size_t)lp[(i + n - 1) % n]];
        const Vec2 &b = vt.pts[(size_t)lp[i]];
        const Vec2 &c = vt.pts[(size_t)lp[(i + 1) % n]];
        double abx = (double)b.x - (double)a.x;
        double aby = (double)b.y - (double)a.y;
        double bcx = (double)c.x - (double)b.x;
        double bcy = (double)c.y - (double)b.y;
        double lab = std::sqrt(abx * abx + aby * aby);
        double lbc = std::sqrt(bcx * bcx + bcy * bcy);
        if (lab < 1e-6 || lbc < 1e-6) {
          lp.erase(lp.begin() + (long)i);
          changed = true;
          break;
        }
        double cr = abx * bcy - aby * bcx;
        double dt = abx * bcx + aby * bcy;
        if (std::fabs(cr) <= 1e-2 * lab * lbc && dt > 0.0) {
          lp.erase(lp.begin() + (long)i);
          changed = true;
          break;
        }
      }
    }
  }

  struct LoopOut {
    std::vector<Vec2> pts;
    double area = 0.0;
    std::vector<std::vector<Vec2>> holes;
  };
  std::vector<LoopOut> outers;
  std::vector<std::vector<Vec2>> hole_loops;
  for (const auto &lp : loops) {
    if (lp.size() < 3) continue;
    LoopOut lo;
    lo.pts.reserve(lp.size());
    for (int id : lp) lo.pts.push_back(vt.pts[(size_t)id]);
    lo.area = signed_area(lo.pts);
    if (lo.area > 1e-3) outers.push_back(std::move(lo));
    else if (lo.area < -1e-3) hole_loops.push_back(std::move(lo.pts));
  }
  if (outers.empty()) return false;
  std::sort(outers.begin(), outers.end(),
            [](const LoopOut &a, const LoopOut &b) {
              return a.area > b.area;
            });

  for (const auto &hole : hole_loops) {
    int best = -1;
    double best_area = 1e30;
    std::vector<Vec2> tests;
    tests.push_back(hole[0]);
    double sx = 0.0, sy = 0.0;
    for (const auto &p : hole) {
      sx += p.x;
      sy += p.y;
    }
    tests.push_back(Vec2{ (float)(sx / (double)hole.size()),
                          (float)(sy / (double)hole.size()) });
    for (size_t i = 0; i < hole.size(); i++) {
      const Vec2 &a = hole[i];
      const Vec2 &b = hole[(i + 1) % hole.size()];
      tests.push_back(Vec2{ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f });
    }
    for (const auto &t : tests) {
      for (size_t oi = 0; oi < outers.size(); oi++) {
        if (!point_in_poly_strict(outers[oi].pts, t.x, t.y)) continue;
        if (outers[oi].area < best_area) {
          best_area = outers[oi].area;
          best = (int)oi;
        }
      }
      if (best >= 0) break;
    }
    if (best >= 0) outers[(size_t)best].holes.push_back(hole);
  }

  for (auto &o : outers) {
    EdUnionResult r;
    r.poly = std::move(o.pts);
    r.holes = std::move(o.holes);
    out_islands.push_back(std::move(r));
  }
  return !out_islands.empty();
}

static inline bool ed_rooms_overlap_or_touch(const EdRoom &a,
                                             const EdRoom &b) {
  using namespace ed_poly_detail;
  auto bbox_of = [](const EdRoom &r, float &x0, float &y0, float &x1,
                    float &y1) {
    if (r.poly.empty()) {
      x0 = y0 = x1 = y1 = 0.0f;
      return;
    }
    x0 = x1 = r.poly[0].x;
    y0 = y1 = r.poly[0].y;
    for (const auto &p : r.poly) {
      if (p.x < x0) x0 = p.x;
      if (p.x > x1) x1 = p.x;
      if (p.y < y0) y0 = p.y;
      if (p.y > y1) y1 = p.y;
    }
  };
  const double eps = 0.05;
  float ax0, ay0, ax1, ay1, bx0, by0, bx1, by1;
  bbox_of(a, ax0, ay0, ax1, ay1);
  bbox_of(b, bx0, by0, bx1, by1);
  if (ax1 + (float)eps < bx0 || bx1 + (float)eps < ax0 ||
      ay1 + (float)eps < by0 || by1 + (float)eps < ay0) {
    return false;
  }
  auto each_loop = [](const EdRoom &r, auto fn) {
    if (r.poly.size() >= 2) {
      std::vector<Vec2> flat;
      ed_room_flatten_poly(r, flat);
      if (flat.size() >= 2) fn(flat);
    }
    for (const auto &h : r.holes) {
      if (h.size() >= 2) fn(h);
    }
  };
  bool hit = false;
  each_loop(a, [&](const std::vector<Vec2> &pa) {
    if (hit) return;
    each_loop(b, [&](const std::vector<Vec2> &pb) {
      if (hit) return;
      for (size_t i = 0; i < pa.size() && !hit; i++) {
        const Vec2 &a0 = pa[i];
        const Vec2 &a1 = pa[(i + 1) % pa.size()];
        for (size_t j = 0; j < pb.size() && !hit; j++) {
          const Vec2 &b0 = pb[j];
          const Vec2 &b1 = pb[(j + 1) % pb.size()];
          if (segments_touch_or_cross(a0, a1, b0, b1, eps)) hit = true;
        }
      }
    });
  });
  if (hit) return true;
  for (const auto &p : a.poly) {
    if (ed_room_contains(b, p.x, p.y)) return true;
  }
  for (const auto &p : b.poly) {
    if (ed_room_contains(a, p.x, p.y)) return true;
  }
  return false;
}

static inline bool ed_project_union_rooms(
    EdProject &proj, const std::vector<uint32_t> &room_uids,
    EdUnionProjectStats *out = nullptr) {
  using namespace ed_poly_detail;
  std::vector<uint32_t> uids;
  for (uint32_t uid : room_uids) {
    bool exists = false;
    for (const auto &r : proj.rooms) {
      if (r.uid == uid) {
        exists = true;
        break;
      }
    }
    if (!exists) continue;
    if (std::find(uids.begin(), uids.end(), uid) != uids.end()) continue;
    uids.push_back(uid);
  }
  if (uids.size() < 2) return false;
  std::vector<const EdRoom *> inputs;
  int floor0 = -1;
  for (uint32_t uid : uids) {
    const EdRoom *r = nullptr;
    for (const auto &rr : proj.rooms) {
      if (rr.uid == uid) {
        r = &rr;
        break;
      }
    }
    if (!r) return false;
    if (floor0 < 0) floor0 = r->floor;
    else if (r->floor != floor0) return false;
    inputs.push_back(r);
  }
  std::vector<EdUnionResult> islands;
  if (!ed_union_rooms(inputs, islands)) return false;

  EdRoom primary_style = *inputs[0];
  uint32_t primary_uid = uids[0];
  const int union_floor = floor0;
  proj.push_undo();

  EdRoom *primary = nullptr;
  for (auto &r : proj.rooms) {
    if (r.uid == primary_uid) {
      primary = &r;
      break;
    }
  }
  if (!primary) return false;
  primary->poly = islands[0].poly;
  primary->holes = islands[0].holes;
  primary->poly_curves.clear();
  if (!ed_room_contains(*primary, primary->label_x, primary->label_y)) {
    Vec2 p = find_interior_point(primary->poly, primary->holes);
    primary->label_x = p.x;
    primary->label_y = p.y;
  }

  std::vector<uint32_t> result_uids;
  result_uids.push_back(primary_uid);
  for (size_t i = 1; i < islands.size(); i++) {
    EdRoom nr = primary_style;
    nr.uid = proj.alloc_uid();
    nr.floor = union_floor;
    nr.poly = islands[i].poly;
    nr.holes = islands[i].holes;
    nr.poly_curves.clear();
    if (!ed_room_contains(nr, nr.label_x, nr.label_y)) {
      Vec2 p = find_interior_point(nr.poly, nr.holes);
      nr.label_x = p.x;
      nr.label_y = p.y;
    }
    result_uids.push_back(nr.uid);
    proj.rooms.push_back(std::move(nr));
  }

  auto absorbed = [&](uint32_t uid) {
    for (size_t i = 1; i < uids.size(); i++) {
      if (uids[i] == uid) return true;
    }
    return false;
  };
  for (auto &l : proj.links) {
    if (absorbed(l.from_uid)) l.from_uid = primary_uid;
    if (absorbed(l.to_uid)) l.to_uid = primary_uid;
  }
  std::vector<EdLink> new_links;
  std::set<std::tuple<uint32_t, uint32_t, int>> seen;
  for (auto &l : proj.links) {
    if (l.from_uid == l.to_uid) continue;
    auto key = std::make_tuple(l.from_uid, l.to_uid, l.kind);
    if (!seen.insert(key).second) continue;
    new_links.push_back(std::move(l));
  }
  proj.links.swap(new_links);
  proj.rooms.erase(
      std::remove_if(proj.rooms.begin(), proj.rooms.end(),
                     [&](const EdRoom &r) { return absorbed(r.uid); }),
      proj.rooms.end());

  if (out) {
    out->islands = (int)islands.size();
    out->absorbed = (int)uids.size() - 1;
    out->vertices = 0;
    for (const auto &isl : islands) {
      out->vertices += (int)isl.poly.size();
      for (const auto &h : isl.holes) out->vertices += (int)h.size();
    }
    out->result_uids = result_uids;
  }
  return true;
}

static inline EdStair ed_stair_normalized(const EdStair &s) {
  EdStair r = s;
  if (r.x0 > r.x1) std::swap(r.x0, r.x1);
  if (r.y0 > r.y1) std::swap(r.y0, r.y1);
  return r;
}

static inline void ed_stair_update_after_trim(EdStair &s) {
  ed_stair_update_step_count_from_size(s);
  s.dest_x = (s.x0 + s.x1) * 0.5f;
  s.dest_y = (s.y0 + s.y1) * 0.5f;
}

static inline bool ed_project_add_stair_procedural(
    EdProject &proj, const EdStair &new_stair, bool auto_join,
    std::vector<uint32_t> *out_created_uids = nullptr) {
  EdStair ns = ed_stair_normalized(new_stair);
  ed_stair_normalize_step_size(ns);
  if (ns.step_size < 1.0f) ns.step_size = ED_DEFAULT_STAIR_STEP_SIZE;
  if (!ns.is_landing) ed_stair_update_step_count_from_size(ns);
  if (ns.has_transition && ns.dest_x == 0.0f && ns.dest_y == 0.0f) {
    ns.dest_x = (ns.x0 + ns.x1) * 0.5f;
    ns.dest_y = (ns.y0 + ns.y1) * 0.5f;
  }
  proj.push_undo();
  if (out_created_uids) out_created_uids->clear();
  auto note_created = [&](uint32_t uid) {
    if (out_created_uids && uid != 0) out_created_uids->push_back(uid);
  };
  if (!auto_join || ns.is_landing) {
    ns.uid = proj.alloc_uid();
    proj.stairs.push_back(ns);
    note_created(ns.uid);
    return true;
  }
  ns.uid = 0;
  std::vector<EdStair> pending;
  pending.push_back(ns);
  int guard = 0;
  while (!pending.empty() && guard++ < 1000) {
    EdStair cur = ed_stair_normalized(pending.back());
    pending.pop_back();
    int hit_idx = -1;
    float ix0 = 0.0f, iy0 = 0.0f, ix1 = 0.0f, iy1 = 0.0f;
    for (size_t i = 0; i < proj.stairs.size(); i++) {
      const EdStair &o = proj.stairs[i];
      if (o.floor != cur.floor) continue;
      if (!o.is_landing && o.vertical_run == cur.vertical_run) continue;
      float ax0 = std::min(o.x0, o.x1);
      float ax1 = std::max(o.x0, o.x1);
      float ay0 = std::min(o.y0, o.y1);
      float ay1 = std::max(o.y0, o.y1);
      float ox0 = std::max(ax0, cur.x0);
      float ox1 = std::min(ax1, cur.x1);
      float oy0 = std::max(ay0, cur.y0);
      float oy1 = std::min(ay1, cur.y1);
      if (ox1 - ox0 >= 4.0f && oy1 - oy0 >= 4.0f) {
        hit_idx = (int)i;
        ix0 = ox0;
        iy0 = oy0;
        ix1 = ox1;
        iy1 = oy1;
        break;
      }
    }
    if (hit_idx < 0) {
      cur.uid = proj.alloc_uid();
      proj.stairs.push_back(cur);
      note_created(cur.uid);
      continue;
    }

    EdStair other = ed_stair_normalized(proj.stairs[(size_t)hit_idx]);
    uint32_t other_uid = proj.stairs[(size_t)hit_idx].uid;

    if (other.is_landing) {
      std::vector<EdStair> new_parts;
      if (!cur.vertical_run) {
        if (ix0 - cur.x0 >= 10.0f) {
          EdStair st = cur;
          st.x0 = cur.x0;
          st.x1 = ix0;
          st.rail_r = false;
          ed_stair_update_after_trim(st);
          new_parts.push_back(st);
          other.rail_l = false;
        }
        if (cur.x1 - ix1 >= 10.0f) {
          EdStair st = cur;
          st.x0 = ix1;
          st.x1 = cur.x1;
          st.rail_l = false;
          ed_stair_update_after_trim(st);
          new_parts.push_back(st);
          other.rail_r = false;
        }
      } else {
        if (iy0 - cur.y0 >= 10.0f) {
          EdStair st = cur;
          st.y0 = cur.y0;
          st.y1 = iy0;
          st.rail_b = false;
          ed_stair_update_after_trim(st);
          new_parts.push_back(st);
          other.rail_t = false;
        }
        if (cur.y1 - iy1 >= 10.0f) {
          EdStair st = cur;
          st.y0 = iy1;
          st.y1 = cur.y1;
          st.rail_t = false;
          ed_stair_update_after_trim(st);
          new_parts.push_back(st);
          other.rail_b = false;
        }
      }
      other.uid = other_uid;
      proj.stairs[(size_t)hit_idx] = other;
      for (size_t k = 0; k < new_parts.size(); k++) {
        new_parts[k].uid = 0;
        pending.push_back(new_parts[k]);
      }
      continue;
    }

    bool cur_h = !cur.vertical_run;
    EdStair h = cur_h ? cur : other;
    EdStair v = cur_h ? other : cur;
    bool h_existing = !cur_h;

    /* Flush corner snapping for small perpendicular overshoots. */
    if (h.y0 < iy0 && iy0 - h.y0 <= 10.0f) h.y0 = iy0;
    if (h.y1 > iy1 && h.y1 - iy1 <= 10.0f) h.y1 = iy1;
    if (v.x0 < ix0 && ix0 - v.x0 <= 10.0f) v.x0 = ix0;
    if (v.x1 > ix1 && v.x1 - ix1 <= 10.0f) v.x1 = ix1;

    bool has_left_H = (ix0 - h.x0 >= 10.0f);
    bool has_right_H = (h.x1 - ix1 >= 10.0f);
    bool has_top_V = (iy0 - v.y0 >= 10.0f);
    bool has_bot_V = (v.y1 - iy1 >= 10.0f);

    std::vector<EdStair> h_stubs;
    if (has_left_H) {
      EdStair st = h;
      st.x0 = h.x0;
      st.x1 = ix0;
      st.rail_r = false;
      ed_stair_update_after_trim(st);
      h_stubs.push_back(st);
    }
    if (has_right_H) {
      EdStair st = h;
      st.x0 = ix1;
      st.x1 = h.x1;
      st.rail_l = false;
      ed_stair_update_after_trim(st);
      h_stubs.push_back(st);
    }
    std::vector<EdStair> v_stubs;
    if (has_top_V) {
      EdStair st = v;
      st.y0 = v.y0;
      st.y1 = iy0;
      st.rail_b = false;
      ed_stair_update_after_trim(st);
      v_stubs.push_back(st);
    }
    if (has_bot_V) {
      EdStair st = v;
      st.y0 = iy1;
      st.y1 = v.y1;
      st.rail_t = false;
      ed_stair_update_after_trim(st);
      v_stubs.push_back(st);
    }

    EdStair landing;
    landing.floor = ns.floor;
    landing.name = "Stair Landing";
    landing.x0 = ix0;
    landing.y0 = iy0;
    landing.x1 = ix1;
    landing.y1 = iy1;
    landing.is_landing = true;
    landing.vertical_run = false;
    landing.rail_l = !has_left_H;
    landing.rail_r = !has_right_H;
    landing.rail_t = !has_top_V;
    landing.rail_b = !has_bot_V;
    landing.dest_x = (ix0 + ix1) * 0.5f;
    landing.dest_y = (iy0 + iy1) * 0.5f;
    landing.step_size = ED_DEFAULT_STAIR_STEP_SIZE;
    landing.uid = proj.alloc_uid();

    std::vector<EdStair> existing_stubs;
    std::vector<EdStair> new_stubs;
    if (h_existing) {
      existing_stubs = h_stubs;
      new_stubs = v_stubs;
    } else {
      existing_stubs = v_stubs;
      new_stubs = h_stubs;
    }

    if (existing_stubs.empty()) {
      proj.stairs.erase(proj.stairs.begin() + (long)hit_idx);
    } else {
      existing_stubs[0].uid =
          other_uid != 0 ? other_uid : proj.alloc_uid();
      proj.stairs[(size_t)hit_idx] = existing_stubs[0];
      for (size_t k = 1; k < existing_stubs.size(); k++) {
        existing_stubs[k].uid = proj.alloc_uid();
        uint32_t nu = existing_stubs[k].uid;
        proj.stairs.push_back(existing_stubs[k]);
        note_created(nu);
      }
    }
    uint32_t luid = landing.uid;
    proj.stairs.push_back(landing);
    note_created(luid);
    for (size_t k = 0; k < new_stubs.size(); k++) {
      new_stubs[k].uid = 0;
      pending.push_back(new_stubs[k]);
    }
  }
  return true;
}

#endif
