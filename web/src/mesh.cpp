#include "mesh.h"
#include <unordered_map>

V3 lin(uint32_t hex) {
  V3 o;
  for (int k = 0; k < 3; k++) {
    double v = ((hex >> (16 - k * 8)) & 255) / 255.0;
    o[k] = v <= .04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
  }
  return o;
}

/** A box with rounded edges. */
Mesh& Mesh::box(double cx, double cy, double cz, double hx, double hy, double hz, double r) {
  const V3 h{hx, hy, hz}, C{cx, cy, cz};
  r = std::min({r, hx, hy, hz});
  for (int a = 0; a < 3; a++)
    for (int s : {-1, 1}) {
      const int b = (a + 1) % 3, d = (a + 2) % 3;
      int id[36], q_ = 0;
      auto row = [&](int k, int j) {
        const double w[6] = {-h[k], -h[k] + r * .42, -h[k] + r, h[k] - r, h[k] - r * .42, h[k]};
        return w[j];
      };
      for (int u = 0; u < 6; u++)
        for (int w = 0; w < 6; w++) {
          V3 p, q;
          p[a] = s * h[a];
          p[b] = row(b, u);
          p[d] = row(d, w);
          for (int k = 0; k < 3; k++) q[k] = clamp(p[k], -h[k] + r, h[k] - r);
          const V3 nn = norm(p - q);
          id[q_++] = put(C + q + nn * r, nn);
        }
      for (int x = 0; x < 5; x++)
        for (int y = 0; y < 5; y++) {
          const int o = x * 6 + y;
          if (s > 0)
            quad(id[o], id[o + 6], id[o + 7], id[o + 1]);
          else
            quad(id[o], id[o + 1], id[o + 7], id[o + 6]);
        }
    }
  return *this;
}

/** A pipe along points. */
Mesh& Mesh::tube(const Path& pts, const Radius& r, int seg, bool caps) {
  const int N = pts.size();
  V3 up;
  int first = 0, last = 0, before = -1;
  V3 t0, t1;
  for (int k = 0; k < N; k++) {
    const V3 t = norm(pts[std::min(N - 1, k + 1)] - pts[std::max(0, k - 1)]);
    up = k ? norm(up - t * dot(up, t)) : norm(cross(t, std::abs(t.y) < .9 ? V3{0, 1, 0} : V3{1, 0, 0}));
    const V3 side = cross(t, up);
    const double R = r.f(k / (N - 1.0));
    const int ring = n;
    for (int j = 0; j <= seg; j++) {
      const double a = (double)j / seg * TAU;
      const V3 d = up * std::cos(a) + side * std::sin(a);
      put(pts[k] + d * R, d);
    }
    if (before >= 0)
      for (int j = 0; j < seg; j++) quad(before + j, ring + j, ring + j + 1, before + j + 1);
    before = ring;
    if (!k) {
      first = ring;
      t0 = t;
    }
    last = ring;
    t1 = t;
  }
  if (caps)
    for (int s : {-1, 1}) {
      const V3 d = (s > 0 ? t1 : t0) * s;
      const int ring = s > 0 ? last : first, mid = put(pts[s > 0 ? N - 1 : 0], d), o = n;
      for (int k = 0; k <= seg; k++) put(at(ring + k), d);
      for (int k = 0; k < seg; k++)
        if (s > 0)
          tri(mid, o + k, o + k + 1);
        else
          tri(mid, o + k + 1, o + k);
    }
  return *this;
}

/** Turned round z: profile of (radius, z), from one end to the other. */
Mesh& Mesh::lathe(const Poly& P, int seg, double crease) {
  const int N = P.size();
  auto edge = [&](int k) {
    V2 d{P[k + 1].y - P[k].y, -(P[k + 1].x - P[k].x)};
    double l = hyp2(d.x, d.y);
    if (l == 0) l = 1;
    return V2{d.x / l, d.y / l};
  };
  for (int k = 0; k < N - 1; k++) {
    const V2 e = edge(k), p = k ? edge(k - 1) : e, q = k < N - 2 ? edge(k + 1) : e;
    auto mix = [&](V2 o) {
      return o.x * e.x + o.y * e.y > crease ? V2{(o.x + e.x) / 2, (o.y + e.y) / 2} : e;
    };
    const V2 A = mix(p), B = mix(q);
    const int id = n;
    for (int j = 0; j <= seg; j++) {
      const double a = (double)j / seg * TAU, C = std::cos(a), S = std::sin(a);
      put({P[k].x * C, P[k].x * S, P[k].y}, norm({A.x * C, A.x * S, A.y}));
      put({P[k + 1].x * C, P[k + 1].x * S, P[k + 1].y}, norm({B.x * C, B.x * S, B.y}));
    }
    for (int j = 0; j < seg; j++) quad(id + j * 2, id + j * 2 + 2, id + j * 2 + 3, id + j * 2 + 1);
  }
  return *this;
}

/** Cuts a flat outline into triangles, ear after ear. */
static std::vector<std::array<int, 3>> earcut(const Poly& p) {
  std::vector<int> id(p.size());
  for (size_t k = 0; k < id.size(); k++) id[k] = k;
  std::vector<std::array<int, 3>> out;
  auto area = [&](int a, int b, int c) {
    return (p[b].x - p[a].x) * (p[c].y - p[a].y) - (p[b].y - p[a].y) * (p[c].x - p[a].x);
  };
  int guard = 9999;
  while (id.size() > 3 && guard--) {
    bool cut = false;
    const int N = id.size();
    for (int k = 0; k < N; k++) {
      const int a = id[(k + N - 1) % N], b = id[k], c = id[(k + 1) % N];
      if (area(a, b, c) <= 1e-12) continue;
      bool in = false;
      for (int q : id)
        if (q != a && q != b && q != c && area(a, b, q) >= 0 && area(b, c, q) >= 0 && area(c, a, q) >= 0) {
          in = true;
          break;
        }
      if (in) continue;
      out.push_back({a, b, c});
      id.erase(id.begin() + k);
      cut = true;
      break;
    }
    if (!cut) id.erase(id.begin());
  }
  if (id.size() == 3) out.push_back({id[0], id[1], id[2]});
  return out;
}

/** A flat outline (x, y; counter-clockwise seen from +z) given thickness from z0 to z1, with a bevel. */
Mesh& Mesh::slab(const Poly& P, double z0, double z1, double bevel) {
  const int N = P.size();
  Poly E(N), in(N);
  for (int k = 0; k < N; k++) {
    const V2 p = P[k], q = P[(k + 1) % N];
    double l = hyp2(q.x - p.x, q.y - p.y);
    if (l == 0) l = 1;
    E[k] = {(q.y - p.y) / l, -(q.x - p.x) / l};
  }
  for (int k = 0; k < N; k++) {
    const V2 a = E[(k + N - 1) % N], b = E[k];
    const double w = bevel / std::max(.35, 1 + a.x * b.x + a.y * b.y);
    in[k] = {P[k].x - (a.x + b.x) * w, P[k].y - (a.y + b.y) * w};
  }
  for (int k = 0; k < N; k++) {
    const int j = (k + 1) % N;
    const V2 e = E[k];
    auto soft = [&](V2 o) {
      return o.x * e.x + o.y * e.y > .8 ? norm({o.x + e.x, o.y + e.y, 0}) : V3{e.x, e.y, 0};
    };
    const V3 A = soft(E[(k + N - 1) % N]), B = soft(E[j]);
    auto t = [](V3 q, double s) { return norm({q.x, q.y, s}); };
    auto strip = [&](V2 pa, V2 pb, double za, V2 qa, V2 qb, double zb, V3 a0, V3 a1, V3 b0, V3 b1) {
      const int a = put({pa.x, pa.y, za}, a0), b = put({pb.x, pb.y, za}, b0), d = put({qb.x, qb.y, zb}, b1),
                f = put({qa.x, qa.y, zb}, a1);
      quad(a, b, d, f);
    };
    strip(P[k], P[j], z0 + bevel, P[k], P[j], z1 - bevel, A, A, B, B);
    strip(P[k], P[j], z1 - bevel, in[k], in[j], z1, A, t(A, 1.4), B, t(B, 1.4));
    strip(in[k], in[j], z0, P[k], P[j], z0 + bevel, t(A, -1.4), A, t(B, -1.4), B);
  }
  const auto T = earcut(in);
  for (int s : {1, -1}) {
    const int o = n;
    for (V2 p : in) put({p.x, p.y, s > 0 ? z1 : z0}, {0, 0, (double)s});
    for (auto& q : T)
      if (s > 0)
        tri(o + q[0], o + q[1], o + q[2]);
      else
        tri(o + q[0], o + q[2], o + q[1]);
  }
  return *this;
}

/** A ball, or an egg. */
Mesh& Mesh::ball(V3 C, double rx, double ry, double rz, int seg) {
  const int id = n;
  for (int j = 0; j <= seg / 2; j++)
    for (int k = 0; k <= seg; k++) {
      const double a = j / (seg / 2.0) * PI, b = (double)k / seg * TAU;
      const V3 d{std::sin(a) * std::cos(b), std::cos(a), std::sin(a) * std::sin(b)};
      put({C.x + d.x * rx, C.y + d.y * ry, C.z + d.z * rz}, norm({d.x / rx, d.y / ry, d.z / rz}));
    }
  for (int j = 0; j < seg / 2; j++)
    for (int k = 0; k < seg; k++) {
      const int o = id + j * (seg + 1) + k;
      quad(o, o + 1, o + seg + 2, o + seg + 1);
    }
  return *this;
}

/** Moves everything since `from` by a matrix. */
Mesh& Mesh::place(int from, const Mat& M) {
  const V3 z = apply(M, {});
  for (int k = from; k < n; k++) {
    at(k, apply(M, at(k)));
    nrm(k, norm(apply(M, nrm(k)) - z));
  }
  return *this;
}

/** Smooth normals from the faces, for shapes that were pushed about. Same places share one. */
Mesh& Mesh::round() {
  std::unordered_map<uint64_t, V3> N;
  auto key = [&](int k) {
    const V3 p = at(k);
    uint64_t o = 0;
    for (int a = 0; a < 3; a++) o = o << 21 | (uint64_t)((iround(p[a] * 2e5 / 4) + (1 << 20)) & 0x1fffff);
    return o;
  };
  for (size_t t = 0; t < i.size(); t += 3) {
    const V3 a = at(i[t]), q = cross(at(i[t + 1]) - a, at(i[t + 2]) - a);
    for (int k = 0; k < 3; k++) {
      V3& o = N[key(i[t + k])];
      o = o + q;
    }
  }
  V3 mid;
  for (int k = 0; k < n; k++) mid = mid + at(k);
  mid = mid * (1.0 / n);
  double sum = 0;
  std::vector<V3> all(n);
  for (int k = 0; k < n; k++) {
    all[k] = norm(N[key(k)]);
    sum += dot(all[k], at(k) - mid);
  }
  for (int k = 0; k < n; k++) nrm(k, all[k] * (sum < 0 ? -1 : 1));
  return *this;  // outward, whichever way the faces were wound
}
