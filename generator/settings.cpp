#include "xbrz.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
using namespace std;
using Pix = uint32_t;
const string codes[] = {"SOLOAD", "SOSAVE", "SORSTRT",
                        "SOMAIN", "SOQUIT", "SORETRN"};
const string words[] = {"載入遊戲", "儲存遊戲", "重新開始場景",
                        "主選單",   "離開遊戲", "回到遊戲"};
vector<Pix> frame(string root, string key, int idx) {
  ifstream f(root + "/" + key + ".DEF", ios::binary);
  vector<unsigned char> d((istreambuf_iterator<char>(f)), {});
  auto u = [&](int a) {
    uint32_t t;
    memcpy(&t, &d.at(a), 4);
    return t;
  };
  int p = u(826 + 4 * idx);
  if (u(p + 4) != 1 || u(p + 16) != 100 || u(p + 20) != 48)
    throw runtime_error("Unexpected DEF");
  p += 32;
  vector<Pix> pixels(4800);
  for (int y = 0; y < 48; y++) {
    int a = p + u(p + 4 * y), x = 0;
    while (x < 100) {
      int c = d.at(a++), len = d.at(a++) + 1;
      while (len--) {
        int b = 16 + 3 * (c == 255 ? d.at(a++) : c);
        pixels.at(y * 100 + x++) =
            0xff000000 | (d.at(b) << 16) | (d.at(b + 1) << 8) | d.at(b + 2);
      }
    }
  }
  return pixels;
}
// Use the original bright Load face and the normal Save face as templates.
// Sample clean strips above and below the caption to continue the gold grain.
vector<Pix> gold(string root, int idx, int k, bool light) {
  auto src = frame(root, codes[light ? 0 : 1], idx), base = src;
  for (int y = 13; y <= 35; y++)
    for (int x = 11; x <= 89; x++) {
      int i = y * 100 + x;
      int top = 6 + (y * 5) % 7, bottom = 36 + (y * 5) % 6;
      double v = double(y - top) / (bottom - top);
      int edge = x < 50 ? 7 : 92;
      int sx = 6 + (x * 13 / 17) % 5;
      int tx = (x < 50 ? sx : 99 - sx);
      auto rgb = [&](int a, int b, int sh) {
        return int(src[b * 100 + a] >> sh & 255);
      };
      Pix color = 0xff000000;
      for (int q : {0, 8, 16}) {
        double middle = rgb(x, top, q) * (1 - v) + rgb(x, bottom, q) * v;
        double residual = rgb(edge, y, q) - rgb(edge, top, q) * (1 - v) -
                          rgb(edge, bottom, q) * v;
        double texture = rgb(tx, y, q) - rgb(edge, y, q);
        int value = clamp(int(round(middle + residual * 0.38 + texture * 0.35)),
                          0, 255);
        color |= Pix(value) << q;
      }
      base[i] = color;
    }
  vector<Pix> out(4800 * k * k);
  xbrz::scale(k, base.data(), out.data(), 100, 48, xbrz::ColorFormat::ARGB, {});
  return out;
}
void line(SDL_Surface *dst, string text, TTF_Font *font, int cy, int stride,
          int k) {
  int w = dst->w, h = dst->h, n = text.size() / 3;

  vector<unsigned char> mask(w * h);
  for (int j = 0; j < n; j++) {
    auto glyph = TTF_RenderText_Blended(font, text.substr(j * 3, 3).c_str(), 3,
                                        {255, 255, 255, 255});
    if (!glyph)
      throw runtime_error(SDL_GetError());
    auto s = SDL_ConvertSurface(glyph, SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(glyph);
    auto alpha = [&](int x, int y) -> int {
      return ((Pix *)((char *)s->pixels + s->pitch * y))[x] >> 24;
    };
    int y0 = s->h, y1 = 0;
    for (int y = 0; y < s->h; y++)
      for (int x = 0; x < s->w; x++)
        if (alpha(x, y) > 20) {
          y0 = min(y0, y);
          y1 = max(y1, y);
        }
    int ox = (w + (2 * j + 1 - n) * stride) * 2 - s->w / 2;
    int oy = cy * 4 - (y0 + y1 + 1) / 2;
    vector<int> sum(w * h);
    for (int y = 0; y < s->h; y++)
      for (int x = 0; x < s->w; x++)
        if (int a = alpha(x, y))
          sum.at(((y + oy) / 4) * w + (x + ox) / 4) += a;
    for (int i = 0; i < w * h; i++)
      mask[i] = max<int>(mask[i], (sum[i] + 8) / 16);
    SDL_DestroySurface(s);
  }
  // Sample near the scenario label resolution, then scale its coverage with
  // xBRZ.
  constexpr int factor = 12;
  int mw = 100 * factor / 10, mh = round(48 * factor / 10.);
  vector<Pix> low(mw * mh), up(mw * mh * k * k);
  auto sample = [](auto &src, int sw, int sh, int x, int y, int tw, int th) {
    double left = x * double(sw) / tw, right = (x + 1) * double(sw) / tw,
           top = y * double(sh) / th, bottom = (y + 1) * double(sh) / th,
           val = 0;
    for (int yy = int(top); yy < bottom; yy++)
      for (int xx = int(left); xx < right; xx++)
        val += (src[yy * sw + xx] & 255) *
               (min(right, xx + 1.) - max(left, double(xx))) *
               (min(bottom, yy + 1.) - max(top, double(yy)));
    return int(round(val / ((right - left) * (bottom - top))));
  };
  for (int y = 0; y < mh; y++)
    for (int x = 0; x < mw; x++)
      low[y * mw + x] = 0xff000000 | 0x10101 * sample(mask, w, h, x, y, mw, mh);
  xbrz::scale(k, low.data(), up.data(), mw, mh, xbrz::ColorFormat::ARGB, {});
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      mask[y * w + x] = clamp(
          int((sample(up, mw * k, mh * k, x, y, w, h) - 110) * 1.16 + 110), 0,
          255);
  // Filter glyph coverage only. Keep the gold plate untouched.
  double sigma = 0.31 * k / 2;
  if (sigma > 0)
    for (int step : {1, w}) {
      auto prev = mask;
      for (int y = 5; y < h - 5; y++)
        for (int x = 5; x < w - 5; x++) {
          int i = y * w + x;
          double total = 0, ink = 0;
          for (int t = -4; t <= 4; t++) {
            double weight = exp(-t * t / (2 * sigma * sigma));
            total += weight;
            ink += weight * prev[i + t * step];
          }
          mask[i] = round(ink / total);
        }
    }
  // Soft white edge around the ink, then a stronger engraved highlight below
  // it.
  auto soft = mask;
  for (int pass = 0; pass < k; pass++) {
    auto prev = soft;
    for (int y = 1; y < h - 1; y++)
      for (int x = 1; x < w - 1; x++) {
        int i = y * w + x;
        soft[i] = (4 * prev[i] +
                   2 * (prev[i - 1] + prev[i + 1] + prev[i - w] + prev[i + w]) +
                   prev[i - w - 1] + prev[i - w + 1] + prev[i + w - 1] +
                   prev[i + w + 1] + 8) /
                  16;
      }
  }
  for (int pass = 0; pass < 2; pass++) {

    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        int i = y * w + x;
        int a = mask[i];
        if (!pass) {
          int offset = i - k * w - k;
          int edge =
              (x >= k && y >= k) ? (mask[offset] * 3 + soft[offset]) / 4 : 0;
          a = min(255, edge + soft[i] * 3 / 4);
        }
        if (!a)
          continue;
        auto &px = ((Pix *)dst->pixels)[y * w + x];
        Pix ink = pass ? 0x040302 : 0xfffef7;
        Pix p = 0xff000000;
        for (int q : {0, 8, 16})
          p |= Pix((((px >> q) & 255) * (255 - a) + ((ink >> q) & 255) * a +
                    127) /
                   255)
               << q;
        px = p;
      }
  }
}
int main(int argc, char **argv) {
  if (argc != 4 || !TTF_Init())
    return 1;
  for (int k : {2, 3}) {
    string root = string(argv[3]) + "/content/sprites" + to_string(k) + "x/";
    filesystem::create_directories(root + "tc-settings");
    for (int j = 0; j < 6; j++) {
      ofstream(root + codes[j] + ".json")
          << "{\n  \"sequences\": [{\"group\": 0, \"frames\": [\"tc-settings/"
          << codes[j] << "-0.png\", \"tc-settings/" << codes[j]
          << "-1.png\"]}]\n}\n";
      for (int idx : {0, 1}) {
        auto buf = gold(argv[1], idx, k, j == 0);
        auto dst = SDL_CreateSurfaceFrom(
            100 * k, 48 * k, SDL_PIXELFORMAT_ARGB8888, buf.data(), 400 * k);
        auto font = TTF_OpenFont(argv[2], (j == 2 ? 16.0 : 17.0) * k * 4);
        if (!font)
          throw runtime_error(SDL_GetError());
        TTF_SetFontHinting(font, TTF_HINTING_NONE);
        int cy = (idx ? 25 : 24) * k;
        if (j == 2) {
          line(dst, words[j].substr(0, 6), font, cy - 9 * k, 21 * k, k);
          line(dst, words[j].substr(6), font, cy + 9 * k, 18 * k, k);
        } else
          line(dst, words[j], font, cy, (j == 3 ? 21 : 19) * k, k);
        TTF_CloseFont(font);
        if (!IMG_SavePNG(dst, (root + "tc-settings/" + codes[j] + "-" +
                               to_string(idx) + ".png")
                                  .c_str()))
          throw runtime_error(SDL_GetError());
        SDL_DestroySurface(dst);
      }
    }
  }
}
