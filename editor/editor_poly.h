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
