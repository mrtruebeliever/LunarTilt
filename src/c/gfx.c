#include "gfx.h"

static GBitmap *s_fb;
static uint8_t *s_row[H];
static int16_t s_min[H], s_max[H];

int32_t isqrt(int32_t v) {
  if (v <= 0) return 0;
  int32_t r = 0, bit = 1 << 28;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) {
      v -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return r;
}

int rnd(int n) { return n > 0 ? rand() % n : 0; }
int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int sin_s(int32_t a, int amp) { return sin_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }
int cos_s(int32_t a, int amp) { return cos_lookup(a & 0xFFFF) * amp / TRIG_MAX_RATIO; }

// ---------------------------------------------------------------------------
// Bitmaps
// ---------------------------------------------------------------------------
void bmp_load(Bmp *b, uint32_t res) {
  bmp_free(b);
  b->bmp = gbitmap_create_with_resource(res);
  if (!b->bmp) { APP_LOG(APP_LOG_LEVEL_ERROR, "no room for picture %d, heap %d", (int)res, (int)heap_bytes_free()); return; }
  b->data = gbitmap_get_data(b->bmp);
  b->stride = gbitmap_get_bytes_per_row(b->bmp);
  GRect r = gbitmap_get_bounds(b->bmp);
  b->w = r.size.w;
  b->h = r.size.h;
  switch (gbitmap_get_format(b->bmp)) {
    case GBitmapFormat1BitPalette: b->bpp = 1; break;
    case GBitmapFormat2BitPalette: b->bpp = 2; break;
    case GBitmapFormat4BitPalette: b->bpp = 4; break;
    default: b->bpp = 8; break;
  }
  if (b->bpp < 8) {
    GColor *p = gbitmap_get_palette(b->bmp);
    for (int i = 0; i < 1 << b->bpp; i++) b->pal[i] = p[i].argb;
  }
}

void bmp_free(Bmp *b) {
  if (b->bmp) gbitmap_destroy(b->bmp);
  memset(b, 0, sizeof(*b));
}

void bmp_raw(Bmp *b, uint32_t res, void *room, int w, int h) {
  memset(b, 0, sizeof(*b));
  if (!room) return;
  resource_load(resource_get_handle(res), room, RAW_SIZE(w, h));
  memcpy(b->pal, room, 16);
  b->data = (uint8_t *)room + 16;
  b->stride = w / 2;
  b->bpp = 4;
  b->w = w;
  b->h = h;
}

static inline col bmp_px(const Bmp *b, int x, int y) {
  const uint8_t *r = b->data + y * b->stride;
  switch (b->bpp) {
    case 4: return b->pal[(r[x >> 1] >> (x & 1 ? 0 : 4)) & 15];
    case 2: return b->pal[(r[x >> 2] >> (6 - 2 * (x & 3))) & 3];
    case 1: return b->pal[(r[x >> 3] >> (7 - (x & 7))) & 1];
    default: return r[x];
  }
}

// ---------------------------------------------------------------------------
// Frame buffer
// ---------------------------------------------------------------------------
bool gfx_begin(GContext *ctx) {
  s_fb = graphics_capture_frame_buffer(ctx);
  if (!s_fb) return false;
  for (int y = 0; y < H; y++) {
    GBitmapDataRowInfo r = gbitmap_get_data_row_info(s_fb, y);
    s_row[y] = r.data;
    s_min[y] = r.min_x;
    s_max[y] = r.max_x;
  }
  return true;
}

void gfx_end(GContext *ctx) {
  graphics_release_frame_buffer(ctx, s_fb);
  s_fb = NULL;
}

void px(int x, int y, col c) {
  if (y >= 0 && y < H && x >= s_min[y] && x <= s_max[y]) s_row[y][x] = c;
}

void hline(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  if (x1 >= x0) memset(s_row[y] + x0, c, x1 - x0 + 1);
}

void hdither(int x0, int x1, int y, col c) {
  if (y < 0 || y >= H) return;
  if (x0 < s_min[y]) x0 = s_min[y];
  if (x1 > s_max[y]) x1 = s_max[y];
  for (int x = x0 + ((x0 + y) & 1); x <= x1; x += 2) s_row[y][x] = c;
}

void rect(int x, int y, int w, int h, col c) {
  for (int i = 0; i < h; i++) hline(x, x + w - 1, y + i, c);
}

void ell(int cx, int cy, int rx, int ry, col c) {
  if (rx <= 0 || ry <= 0) return;
  for (int y = -ry; y <= ry; y++) {
    int w = isqrt((int32_t)(ry * ry - y * y) * 64) * rx / (ry * 8);
    hline(cx - w, cx + w, cy + y, c);
  }
}

void ell_o(int cx, int cy, int rx, int ry, col c, col outline) {
  ell(cx, cy, rx, ry, outline);
  ell(cx, cy, rx - 2, ry - 2, c);
}

void tri(GPoint a, GPoint b, GPoint c, col color) {
  GPoint t;
  if (b.y < a.y) { t = a; a = b; b = t; }
  if (c.y < a.y) { t = a; a = c; c = t; }
  if (c.y < b.y) { t = b; b = c; c = t; }
  for (int y = a.y; y <= c.y; y++) {
    int xl = c.y == a.y ? a.x : a.x + (c.x - a.x) * (y - a.y) / (c.y - a.y);
    int xr = y < b.y ? a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y)
           : c.y == b.y ? b.x : b.x + (c.x - b.x) * (y - b.y) / (c.y - b.y);
    if (xl > xr) { int s = xl; xl = xr; xr = s; }
    hline(xl, xr, y, color);
  }
}

void line(int x0, int y0, int x1, int y1, int thick, col c) {
  int dx = abs(x1 - x0), dy = abs(y1 - y0), n = dx > dy ? dx : dy;
  for (int i = 0; i <= n; i++) {
    int x = n ? x0 + (x1 - x0) * i / n : x0, y = n ? y0 + (y1 - y0) * i / n : y0;
    rect(x - thick / 2, y - thick / 2, thick, thick, c);
  }
}

void bg(const Bmp *b, int y0, int y1) {
  if (!b->data) {
    for (int y = y0; y < y1; y++) hline(0, W - 1, y, RGB(1, 1, 2));
    return;
  }
  if (y1 > b->h) y1 = b->h;
  for (int y = y0; y < y1; y++) {
    uint8_t *d = s_row[y];
    int x = s_min[y], xe = s_max[y];
    if (b->bpp == 4) {
      const uint8_t *r = b->data + y * b->stride;
      if (x & 1) { d[x] = b->pal[r[x >> 1] & 15]; x++; }
      for (; x < xe; x += 2) {
        uint8_t v = r[x >> 1];
        d[x] = b->pal[v >> 4];
        d[x + 1] = b->pal[v & 15];
      }
      if (x == xe) d[x] = b->pal[r[x >> 1] >> 4];
    } else {
      for (; x <= xe; x++) d[x] = bmp_px(b, x, y);
    }
  }
}

void spr(const Bmp *b, int sx, int sy, int sw, int sh, int cx, int cy, int scale, bool flip, col tint) {
  if (!b->data || scale < 16) return;
  int dw = sw * scale / 256, dh = sh * scale / 256;
  int x0 = cx - dw / 2, y0 = cy - dh / 2;
  for (int j = 0; j < dh; j++) {
    int y = y0 + j;
    if (y < 0 || y >= H) continue;
    int v = sy + j * 256 / scale;
    if (v >= sy + sh) v = sy + sh - 1;
    for (int i = 0; i < dw; i++) {
      int x = x0 + i;
      if (x < s_min[y] || x > s_max[y]) continue;
      int u = sx + i * 256 / scale;
      if (u >= sx + sw) u = sx + sw - 1;
      if (flip) u = 2 * sx + sw - 1 - u;
      col c = bmp_px(b, u, v);
      if (c & 0xC0) s_row[y][x] = tint ? tint : c;
    }
  }
}

void bits(const char *const *rows, int n, int cx, int cy, int scale, col c) {
  int w = strlen(rows[0]);
  int x0 = cx - w * scale / 2, y0 = cy - n * scale / 2;
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < w; i++) {
      if (rows[j][i] == '#') rect(x0 + i * scale, y0 + j * scale, scale, scale, c);
    }
  }
}

// ---------------------------------------------------------------------------
// Full-screen effects
// ---------------------------------------------------------------------------
void night(int lx, int ly, int lr) {
  col lut[64];
  for (int i = 0; i < 64; i++) {
    int r = i >> 4 & 3, g = i >> 2 & 3, b = i & 3;
    int l = r + g + b;  // 0..9
    lut[i] = l >= 8 ? RGB(1, 1, 3) : l >= 6 ? RGB(1, 1, 2) : l >= 3 ? RGB(0, 0, 2)
           : l >= 1 ? RGB(0, 0, 1) : BLACK;
  }
  for (int y = 0; y < H; y++) {
    // inside the lamp circle the colours stay
    int dy = y - ly, half = lr > 0 && abs(dy) < lr ? isqrt(lr * lr - dy * dy) : -1;
    uint8_t *d = s_row[y];
    for (int x = s_min[y]; x <= s_max[y]; x++) {
      if (half >= 0 && x >= lx - half && x <= lx + half) continue;
      d[x] = lut[d[x] & 63];
    }
  }
}

void fade_white(int level) {
  static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  if (level <= 0) return;
  for (int y = 0; y < H; y++) {
    for (int x = s_min[y]; x <= s_max[y]; x++) {
      if (bayer[y & 3][x & 3] < level) s_row[y][x] = WHITE;
    }
  }
}

// Rows of a 4-bit picture, its left edge at x0.
void bmp_row(const Bmp *b, int by, int x0, int y) {
  if (y < 0 || y >= H || !b->data || b->bpp != 4) return;
  const uint8_t *r = b->data + by * b->stride;
  uint8_t *d = s_row[y];
  int i = s_min[y] - x0, e = s_max[y] - x0;
  if (i < 0) i = 0;
  if (e > b->w - 1) e = b->w - 1;
  d += x0;
  if (i & 1) { d[i] = b->pal[r[i >> 1] & 15]; i++; }
  for (; i < e; i += 2) {
    uint8_t v = r[i >> 1];
    d[i] = b->pal[v >> 4];
    d[i + 1] = b->pal[v & 15];
  }
  if (i == e) d[i] = b->pal[r[i >> 1] >> 4];
}

void darken(int y0, int y1) {
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) {
    uint8_t *d = s_row[y];
    for (int x = s_min[y]; x <= s_max[y]; x++) d[x] = 0xC0 | ((d[x] >> 1) & 0x15);
  }
}

// ---------------------------------------------------------------------------
// The 5x7 letters of a dot-matrix display, one byte per column.
// ---------------------------------------------------------------------------
static const uint8_t FONT[][5] = {
  {0, 0, 0, 0, 0}, {0, 0, 0x5F, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0x23, 0x13, 8, 0x64, 0x62},
  {0, 0, 0, 0, 0}, {0, 5, 3, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0x14, 8, 0x3E, 8, 0x14}, {8, 8, 0x3E, 8, 8},
  {0, 0x50, 0x30, 0, 0}, {8, 8, 8, 8, 8}, {0, 0x60, 0x60, 0, 0}, {0x20, 0x10, 8, 4, 2},
  {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0, 0x42, 0x7F, 0x40, 0}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
  {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {1, 0x71, 9, 5, 3},
  {0x36, 0x49, 0x49, 0x49, 0x36}, {6, 0x49, 0x49, 0x29, 0x1E}, {0, 0x36, 0x36, 0, 0}, {0, 0, 0, 0, 0},
  {8, 0x14, 0x22, 0x41, 0}, {0x14, 0x14, 0x14, 0x14, 0x14}, {0, 0x41, 0x22, 0x14, 8}, {2, 1, 0x51, 9, 6}, {0, 0, 0, 0, 0},
  {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
  {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 9, 9, 9, 1}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 8, 8, 8, 0x7F},
  {0, 0x41, 0x7F, 0x41, 0}, {0x20, 0x40, 0x41, 0x3F, 1}, {0x7F, 8, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
  {0x7F, 2, 0x0C, 2, 0x7F}, {0x7F, 4, 8, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 9, 9, 9, 6},
  {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 9, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {1, 1, 0x7F, 1, 1},
  {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 8, 0x14, 0x63},
  {7, 8, 0x70, 8, 7}, {0x61, 0x51, 0x49, 0x45, 0x43},
};

int dots_width(const char *s, int dot) { return (int)strlen(s) * 6 * dot - dot; }

void dots(const char *s, int x, int y, int dot, col c) {
  for (; *s; s++, x += 6 * dot) {
    if (*s < ' ' || *s > 'Z' || x > W || x < -6 * dot) continue;
    for (int i = 0; i < 5; i++) {
      uint8_t v = FONT[*s - ' '][i];
      for (int j = 0; v; j++, v >>= 1) if (v & 1) rect(x + i * dot, y + j * dot, dot, dot, c);
    }
  }
}
void dots_mid(const char *s, int cx, int y, int dot, col c) { dots(s, cx - dots_width(s, dot) / 2, y, dot, c); }


// ---------------------------------------------------------------------------
// Lunar Tilt
// ---------------------------------------------------------------------------
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

void label(const char *s, int cx, int y, int dot, col c, col c2) {
  int x0 = cx - dots_width(s, dot) / 2, rim = dot > 1 ? 2 : 1;
  for (int pass = 0; pass < 2; pass++) {
    int x = x0;
    for (const char *p = s; *p; p++, x += 6 * dot) {
      if (*p < ' ' || *p > 'Z') continue;
      for (int i = 0; i < 5; i++) {
        uint8_t v = FONT[*p - ' '][i];
        for (int j = 0; v; j++, v >>= 1) {
          if (!(v & 1)) continue;
          if (!pass) rect(x + i * dot - rim, y + j * dot - rim, dot + 2 * rim, dot + 2 * rim, BLACK);
          else rect(x + i * dot, y + j * dot, dot, dot, j < 3 ? c : c2);
        }
      }
    }
  }
}

int label_lines(const char *s, int cx, int y, int dot, col c, col c2) {
  char b[24];
  int y0 = y;
  while (*s) {
    int n = 0;
    while (*s && *s != '/' && n < 23) b[n++] = *s++;
    if (*s == '/') s++;
    b[n] = 0;
    label(b, cx, y, dot, c, c2);
    y += 9 * dot + 1;
  }
  return y - y0;
}

void star5(int x, int y, int r, int32_t turn, col c) {
  GPoint o[5], in[5];
  for (int i = 0; i < 5; i++) {
    int32_t a = turn + 0x10000 * i / 5;
    o[i] = GPoint(x + sin_s(a, r), y - cos_s(a, r));
    in[i] = GPoint(x + sin_s(a + 0x10000 / 10, r * 11 / 20), y - cos_s(a + 0x10000 / 10, r * 11 / 20));
  }
  for (int i = 0; i < 5; i++) { tri(o[i], in[i], in[(i + 4) % 5], c); tri(GPoint(x, y), in[i], in[(i + 4) % 5], c); }
}

void beam(int x, int y0, int y1, int half, int amount, col c) {  // fades towards y0
  for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) {
    int a = amount * (y - y0) / (y1 - y0 + 1);
    for (int i = x - half; i <= x + half; i++) if (BAYER[y & 3][i & 3] < a) px(i, y, c);
  }
}

void haze(int amount, int shift, col c) {
  for (int y = 0; y < H; y++) {
    int a = amount + (((y * 5 + shift / 3) >> 5) & 3) - 1;
    const uint8_t *b = BAYER[y & 3];
    uint8_t *d = s_row[y];
    int s = shift + (y >> 2) * 3;
    if (a > 0) for (int x = s_min[y]; x <= s_max[y]; x++) if (b[(x + s) & 3] < a) d[x] = c;
  }
}

void shadow(int x0, int x1, int y, int n) {
  for (int k = 0; k < n; k++) {
    int yy = y + k;
    if (yy < 0 || yy >= H) continue;
    for (int x = x0 < s_min[yy] ? s_min[yy] : x0; x <= x1 && x <= s_max[yy]; x++) s_row[yy][x] = 0xC0 | ((s_row[yy][x] >> 1) & 0x15);
  }
}

void curtain(const int16_t *from, const int16_t *to, col a, col b, col rim) {
  for (int x = 0; x < W; x++) {
    int y0 = from[x], y1 = to[x] < H ? to[x] : H;
    for (int y = y0 < 0 ? 0 : y0; y < y1; y++) px(x, y, y == y0 ? rim : ((y - y0) >> 1) > BAYER[y & 3][x & 3] ? b : a);
  }
}

static col dim(col c, int by) {  // by = 1: half, 2: a quarter, -1: lighter
  if (by < 0) {
    int r = c >> 4 & 3, g = c >> 2 & 3, b = c & 3;
    return RGB(r < 3 ? r + 1 : 3, g < 3 ? g + 1 : 3, b < 3 ? b + 1 : 3);
  }
  if (!by) return c;
  int r = c >> 4 & 3, g = c >> 2 & 3, b = c & 3;
  if (by == 1) return RGB(r > 0 ? r - 1 : 0, g > 0 ? g - 1 : 0, b > 0 ? b - 1 : 0);
  return RGB(r > 2, g > 2, b > 1);
}

void ground(const int16_t *top, const int16_t *roof, const int8_t *shade, const Rock *r) {
  col pal[5][16];
  for (int i = 0; i < 16; i++) for (int k = 0; k < 5; k++) pal[k][i] = k == 4 ? BLACK : dim(r->tex->pal[i], k - 1);
  const uint8_t *data = r->tex->data;
  int stride = r->tex->stride;
  if (!data) return;
  int first = H;
  for (int x = 0; x < W; x++) if (top[x] < first) first = top[x];
  if (roof || first < 0) first = 0;
  int per = r->step / 6;                  // depth goes with the world, not with the screen
  for (int y = first; y < H; y++) {
    uint8_t *d = s_row[y];
    const uint8_t *t = data + (((r->v + y * r->step) >> 8) & 63) * stride, *b = BAYER[y & 3];
    int32_t u = r->u + s_min[y] * r->step;
    for (int x = s_min[y]; x <= s_max[y]; x++, u += r->step) {
      int k = y - top[x];
      if (k < 0) { if (!roof || (k = roof[x] - y) < 0) continue; }
      if (k < 2) { d[x] = r->edge; continue; }
      if (k == 2 || (k == 3 && ((x + y) & 1))) { d[x] = r->edge2; continue; }
      int l = ((k * per) >> 8) + shade[x] + b[x & 3];
      if (l > 34) l = 34 + ((l - 34) >> 2);
      l = l < 0 ? 0 : l > 79 ? 79 : l;
      int i = (u >> 8) & 63;
      d[x] = pal[l >> 4][(t[i >> 1] >> (i & 1 ? 0 : 4)) & 15];
    }
  }
  for (int x = 0; x < W; x++) {           // the glow of the line
    px(x, top[x] - 1, r->edge2);
    if (x & 1) px(x, top[x] - 2 - (x >> 1 & 1), r->glow);
    if (roof) { px(x, roof[x] + 1, r->edge2); if (x & 1) px(x, roof[x] + 2 + (x >> 1 & 1), r->glow); }
  }
}
