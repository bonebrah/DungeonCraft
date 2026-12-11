// SPDX-License-Identifier: GPL-2.0-or-later
#include "..\Shared\stdafx.h"
#include "WallTexture.h"
#include "Viewport.h"
#include <pnglibconf.h>
#include <png.h>
#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace WallTexture
{
namespace
{
enum Section { sectionA, sectionB, sectionC, sectionD, sectionE, sectionF, sectionG, sectionH, sectionI, sectionJ, sectionK, sectionL, sectionM, sectionN, sectionO, sectionP };
const Pixel key = {255, 0, 255, 0};
// A standard PNG text chunk immediately after IHDR. Length and CRC cover
// the fixed, versioned keyword/value. Ordinary sheets never get this stamp.
const char generatorMark[] = "\0\0\0\x27" "tEXt" "Software\0Dungeon Craft Wall Generator 1" "\x8f\x14\x06\x5a";
const char pngHeader[] = "\x89PNG\r\n\x1a\n" "\0\0\0\x0d" "IHDR";
const DWORD endOfIHDR = 33;
const int maxPixels = 16 * 1024 * 1024;
bool writeBytes(HANDLE file, const void *bytes, DWORD size)
{
  DWORD written = 0;
  return ::WriteFile(file,bytes,size,&written,NULL) && written == size;
}
bool reasonable(int w, int h) { return w > 0 && h > 0 && w <= maxPixels / h; }
bool valid(const Image &image)
{
  return reasonable(image.width, image.height)
    && image.pixels.size() == static_cast<size_t>(image.width * image.height);
}
int width(const RECT &r) { return r.right - r.left; }
int height(const RECT &r) { return r.bottom - r.top; }
int surface(int s)
{
  const int surfaces[] = {sectionA, sectionB, sectionE, sectionE, sectionE, sectionF, sectionG, sectionH, sectionI, sectionP, sectionK, sectionH, sectionH, sectionF, sectionG, sectionP};
  return surfaces[s];
}
int cropX(const Format &f, int s)
{
  return s == sectionD || s == sectionM || s == sectionN ? width(f.rects[surface(s)]) - width(f.rects[s]) : 0;
}
int plane(int shape)
{
  if (shape == sectionA || shape == sectionB) return 0;
  if (shape == sectionE || shape == sectionF || shape == sectionG) return 1;
  return shape == sectionP ? 3 : 2;
}

bool compatible(const Format &f)
{
  if (!reasonable(f.width, f.height) || !reasonable(f.viewportWidth, f.viewportHeight)) return false;
  for (int p = 0; p < 4; ++p)
    if (f.top[p] < 0 || f.bottom[p] > f.viewportHeight+1 || f.bottom[p] <= f.top[p]
        || (p && (f.top[p] <= f.top[p-1] || f.bottom[p] >= f.bottom[p-1]))) return false;

  for (int s = 0; s < 16; ++s)
  {
    const RECT &r = f.rects[s];
    const int shape = surface(s), p = plane(shape);
    if (r.left < 0 || r.top < 0 || (!r.left && !r.top) || r.right > f.width || r.bottom > f.height
        || width(r) <= 0 || height(r) <= 0 || width(r) > width(f.rects[shape])
        || f.offsets[s].y > f.top[p] || f.offsets[s].y + height(r) < f.bottom[p]) return false;
    // Some sheets share C/D with E, N/O with F/G, etc. Only accept exactly
    // equivalent texture mappings wherever two section rectangles overlap.
    for (int j = 0; j < s; ++j)
    {
      RECT overlap;
      if (::IntersectRect(&overlap, &r, &f.rects[j])
          && (shape != surface(j) || cropX(f,s)-r.left != cropX(f,j)-f.rects[j].left
              || f.offsets[s].y-r.top != f.offsets[j].y-f.rects[j].top)) return false;
    }
  }
  // Check the shared vertical edges in the central three map cells.
  // A recognized sheet size alone says nothing about its perspective.
  const int left[] = {sectionA,sectionF,sectionI}, right[] = {sectionB,sectionG,sectionK}, front[] = {sectionE,sectionH,sectionP}, squares[] = {12,9,4};
  int leftEdge = 0, rightEdge = f.viewportWidth;
  for (int row = 0; row < 3; ++row)
  {
    int origin = f.squares[squares[row]].x;
    int xLeft = origin+f.offsets[left[row]].x, xRight = origin+f.offsets[right[row]].x;
    int xFront = origin+f.offsets[front[row]].x+(row == 2 ? width(f.rects[sectionJ]) : 0);
    if (xLeft != leftEdge || xRight+width(f.rects[right[row]]) != rightEdge
        || xLeft+width(f.rects[left[row]]) != xFront || xFront+width(f.rects[front[row]]) != xRight)
      return false;
    leftEdge = xFront;
    rightEdge = xRight;
  }
  return true;
}

double wrap(double x) { return x - std::floor(x); }
BYTE channel(double x) { return static_cast<BYTE>(x + 0.5); }
Pixel sample(const Image &image, double u, double v, bool smooth)
{
  double x = wrap(u) * image.width, y = wrap(v) * image.height;
  if (!smooth)
    return image.pixels[(int(y) % image.height) * image.width + int(x) % image.width];
  x -= 0.5;
  y -= 0.5;
  const double fx = wrap(x), fy = wrap(y);
  const int x0 = (int(std::floor(x)) + image.width) % image.width;
  const int y0 = (int(std::floor(y)) + image.height) % image.height;
  const int xx[] = {x0, (x0 + 1) % image.width};
  const int yy[] = {y0, (y0 + 1) % image.height};
  double alpha = 0, red = 0, green = 0, blue = 0;
  for (int row = 0; row < 2; ++row)
    for (int col = 0; col < 2; ++col)
    {
      Pixel px = image.pixels[yy[row] * image.width + xx[col]];
      double w = (row ? fy : 1-fy) * (col ? fx : 1-fx) * px.a;
      alpha += w;
      red += w * px.r;
      green += w * px.g;
      blue += w * px.b;
    }
  if (alpha < 0.5) return key;
  Pixel result = {channel(blue/alpha), channel(green/alpha), channel(red/alpha), channel(alpha)};
  return result;
}

void blit(const Image &sheet, const Format &f, int square, int section, int dx, Image &view)
{
  const RECT &r = f.rects[section];
  int left = f.squares[square].x + f.offsets[section].x + dx;
  int top = f.squares[square].y + f.offsets[section].y;
  for (int y = 0; y < height(r); ++y)
    for (int x = 0; x < width(r); ++x)
    {
      if (left+x < 0 || top+y < 0 || left+x >= view.width || top+y >= view.height) continue;
      Pixel px = sheet.pixels[(r.top+y)*sheet.width+r.left+x];
      if (px.a) view.pixels[(top+y)*view.width+left+x] = px;
    }
}
}

std::vector<Format> ActiveFormats()
{
  std::vector<Format> result;
  if (WallFormatMgr.GetCount() == 0) return result;
  const WALL_FORMAT_TYPE &base = WallFormatMgr.GetDefinition(0);
  const int reference[] = {sectionA,sectionE,sectionH,sectionP};
  for (int index = 0; index < WallFormatMgr.GetCount() && index < 256; ++index)
  {
    const WALL_FORMAT_TYPE &def = WallFormatMgr.GetDefinition(index);
    if (def.DistantWallCount != 5) continue;
    Format f;
    f.index = index;
    f.viewportWidth = ViewportWidth;
    f.viewportHeight = ViewportHeight;
    f.width = def.ImageWidth;
    f.height = def.ImageHeight;
    bool sameGeometry = true;
    for (int s = 0; s < 16; ++s)
    {
      f.rects[s] = def.m_Rects[s];
      f.offsets[s].x = def.m_Offsets[s].x;
      f.offsets[s].y = def.m_Offsets[s].y;
      if (width(f.rects[s]) != width(base.m_Rects[s]) || f.offsets[s].x != base.m_Offsets[s].x)
        sameGeometry = false;
      if (index == 0)
      {
        // Fallback layout has no declared sheet dimensions. Keep the
        // smallest 4-pixel-aligned canvas covering every source rectangle.
        if (f.rects[s].right > 8192 || f.rects[s].bottom > 8192) { sameGeometry = false; break; }
        f.width = (std::max)(f.width, (int(f.rects[s].right) + 3) & ~3);
        f.height = (std::max)(f.height, (int(f.rects[s].bottom) + 3) & ~3);
      }
    }
    for (int i = 0; i < 15; ++i)
    {
      f.squares[i].x = def.viewport_coords[i].x;
      f.squares[i].y = def.viewport_coords[i].y;
      if (i < 13 && (f.squares[i].y != 0 || f.squares[i].x != base.viewport_coords[i].x))
        sameGeometry = false;
    }
    for (int p = 0; p < 4; ++p)
    {
      const int s = reference[p];
      f.top[p] = base.m_Offsets[s].y;
      f.bottom[p] = f.top[p] + height(base.m_Rects[s]);
    }
    if (!sameGeometry || !compatible(f) || WallFormatMgr.GetFormat(f.width, f.height) != index) continue;
    f.name.Format(index ? "Format %d (%d x %d)" : "Default %d (%d x %d)", index, f.width, f.height);
    result.push_back(f);
  }
  return result;
}

bool LoadPng(const CString &path, Image &image, CString &error)
{
  png_image png = {};
  png.version = PNG_IMAGE_VERSION;
  if (!png_image_begin_read_from_file(&png, path))
  {
    error.Format("Cannot read PNG: %s", png.message);
    png_image_free(&png);
    return false;
  }
  if (png.width > maxPixels || png.height > maxPixels || !reasonable(png.width, png.height))
  {
    error = "Choose a PNG of 16 megapixels or fewer.";
    png_image_free(&png);
    return false;
  }
  png.format = PNG_FORMAT_BGRA;
  Image decoded;
  decoded.width = png.width;
  decoded.height = png.height;
  try { decoded.pixels.resize(decoded.width * decoded.height); }
  catch (const std::bad_alloc &) { png_image_free(&png); error = "Insufficient memory to open this PNG."; return false; }
  const bool ok = png_image_finish_read(&png, NULL, decoded.pixels.data(), 0, NULL) != 0;
  if (!ok) error.Format("Cannot decode PNG: %s", png.message);
  png_image_free(&png);
  if (ok) image = std::move(decoded);
  return ok;
}

bool Generate(const Image &texture, const Format &f, const Settings &s, Image &sheet, CString &error)
{
  if (!valid(texture) || !compatible(f)) { error = "Choose a valid PNG and a supported active layout."; return false; }
  if (!(s.repeatX > 0 && s.repeatX <= 1024 && s.repeatY > 0 && s.repeatY <= 1024
        && s.scale >= 1.0/1024 && s.scale <= 1024 && std::abs(s.offsetX) <= 65536
        && std::abs(s.offsetY) <= 65536 && s.darkening >= 0 && s.darkening <= 1))
  { error = "Check repeat, scale, offset and darkening settings."; return false; }
  Image output;
  output.width = f.width;
  output.height = f.height;
  try { output.pixels.assign(f.width*f.height, key); }
  catch (const std::bad_alloc &) { error = "Insufficient memory to generate this wall."; return false; }
  double repeatX = s.repeatX / s.scale, repeatY = s.repeatY / s.scale;
  if (s.preserveAspect)
  {
    const double aspect = double(width(f.rects[sectionE])) * texture.height /
                          ((f.bottom[1]-f.top[1]) * double(texture.width));
    if (aspect > 1) repeatX *= aspect;
    else repeatY /= aspect;
  }
  for (int sec = 0; sec < 16; ++sec)
  {
    int shape = surface(sec), p = plane(shape);
    bool side = shape != sectionE && shape != sectionH && shape != sectionP;
    bool right = shape == sectionB || shape == sectionG || shape == sectionK;
    const RECT &r = f.rects[sec];
    for (int x = 0; x < width(r); ++x)
    {
      double u = (x + cropX(f,sec) + 0.5) / width(f.rects[shape]);
      double top = f.top[p], bot = f.bottom[p];
      double depth = (std::max)(0, p-1) / 2.0;
      if (side)
      {
        double t = right ? 1-u : u;
        top += (f.top[p+1]-top)*t;
        bot += (f.bottom[p+1]-bot)*t;
        double world = t * (f.bottom[p+1]-f.top[p+1]) / (bot-top);
        depth = (std::max)(0.0, (p - 1 + world) / 2.0);
        if (p == 0)
        {
          // The closest cell continues behind the camera. Its visible part
          // ends at the near face; infer its length from the next full cell.
          const double z0 = 1.0/(f.bottom[0]-f.top[0]), z1 = 1.0/(f.bottom[1]-f.top[1]);
          const double z2 = 1.0/(f.bottom[2]-f.top[2]);
          world = 1 - (1-world) * (z1-z0)/(z2-z1);
        }
        u = right ? 1-world : world;
      }
      const double brightness = 1 - depth * s.darkening;
      for (int y = 0; y < height(r); ++y)
      {
        double v = (f.offsets[sec].y + y + 0.5 - top) / (bot-top);
        if (v < 0 || v >= 1) continue;
        Pixel color = sample(texture, u*repeatX+s.offsetX, v*repeatY+s.offsetY, s.smooth);
        if (color.a < 128) continue;
        color.a = 255;
        color.b = channel(color.b * brightness);
        color.g = channel(color.g * brightness);
        color.r = channel(color.r * brightness);
        // Reserve the native key after RGB555/RGB565 quantization as well.
        if (color.r >= 248 && color.b >= 248 && color.g < 8) color.g = 8;
        output.pixels[(r.top+y)*f.width+r.left+x] = color;
      }
    }
  }
  sheet = std::move(output);
  return true;
}

void CorridorPreview(const Image &sheet, const Format &f, Image &view)
{
  view = Image();
  if (!valid(sheet) || sheet.width != f.width || sheet.height != f.height || !compatible(f)) return;
  view.width = f.viewportWidth;
  view.height = f.viewportHeight;
  const Pixel ceiling = {39,35,32,255}, floor = {48,53,57,255};
  view.pixels.assign(view.width*view.height, ceiling);
  std::fill(view.pixels.begin()+(view.height/2)*view.width, view.pixels.end(), floor);
  blit(sheet,f,4,sectionP,width(f.rects[sectionJ]),view);
  blit(sheet,f,4,sectionI,0,view);
  blit(sheet,f,4,sectionK,0,view);
  blit(sheet,f,9,sectionF,0,view);
  blit(sheet,f,9,sectionG,0,view);
  blit(sheet,f,12,sectionA,0,view);
  blit(sheet,f,12,sectionB,0,view);
}

bool WriteNewPng(const CString &path, const Image &img, CString &error)
{
  if (!valid(img)) { error = "No generated image to write."; return false; }
  png_image png = {};
  png.version = PNG_IMAGE_VERSION;
  png.width = img.width;
  png.height = img.height;
  // CDX discards PNG alpha on upload and keys by RGB.
  png.format = PNG_FORMAT_BGR;
  std::vector<BYTE> bgr, encoded;
  png_alloc_size_t size = 0;
  try
  {
    bgr.reserve(img.pixels.size()*3);
    for (const Pixel &p : img.pixels) { bgr.push_back(p.b); bgr.push_back(p.g); bgr.push_back(p.r); }
    if (!png_image_write_to_memory(&png,NULL,&size,0,bgr.data(),0,NULL))
    { error.Format("Cannot encode PNG: %s",png.message); return false; }
    encoded.resize(size);
  }
  catch (const std::bad_alloc &) { error = "Insufficient memory to encode PNG."; return false; }
  if (!png_image_write_to_memory(&png,encoded.data(),&size,0,bgr.data(),0,NULL))
  { error.Format("Cannot encode PNG: %s",png.message); return false; }
  HANDLE file = ::CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE)
  { error.Format("Cannot create a new PNG here (Windows error %lu).",GetLastError()); return false; }
  bool ok = size >= endOfIHDR && writeBytes(file,encoded.data(),endOfIHDR)
            && writeBytes(file,generatorMark,sizeof(generatorMark)-1)
            && writeBytes(file,encoded.data()+endOfIHDR,static_cast<DWORD>(size)-endOfIHDR)
            && ::FlushFileBuffers(file);
  if (!::CloseHandle(file)) ok = false;
  if (!ok) { ::DeleteFile(path); error = "Could not finish writing the PNG."; }
  return ok;
}

bool IsGeneratedPng(const CString &path)
{
  HANDLE file = ::CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE) return false;
  BYTE header[endOfIHDR + sizeof(generatorMark)-1];
  DWORD count = 0;
  bool match = ::ReadFile(file,header,sizeof(header),&count,NULL) && count == sizeof(header)
               && memcmp(header,pngHeader,sizeof(pngHeader)-1) == 0
               && memcmp(header+endOfIHDR,generatorMark,sizeof(generatorMark)-1) == 0;
  ::CloseHandle(file);
  return match;
}
}
