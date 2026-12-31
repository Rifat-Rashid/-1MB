#include "pen.h"
#include <android/bitmap.h>
#include <cstdlib>

static JNIEnv* E;
static jclass cBitmap, cCanvas, cPaint, cPath;
static jobject argb, FILL, STROKE, ATOP, OVER, ROUND, BUTT, JOIN, MITER, faces[2], ruler;
static jmethodID mBitmap, mCanvas, mPaint, mPath, mSave, mRestore, mClip, mMove, mTurn, mGrow, mDraw, mText,
    mReset, mTo, mLine, mBend, mCurve, mRing, mClose, mColour, mWidth, mStyle, mMode, mCap, mJoin, mMiter,
    mSize, mFace, mWide, mRecycle;
static jobject CW;

static jobject keep(jobject o) {
  jobject g = E->NewGlobalRef(o);
  E->DeleteLocalRef(o);
  return g;
}

void Pen::uses(JNIEnv* env) {
  if (E) {
    E = env;
    return;
  }
  E = env;
  auto cls = [](const char* n) { return (jclass)keep(E->FindClass(n)); };
  auto fixed = [](const char* c, const char* f) {
    jclass k = E->FindClass(c);
    std::string s = std::string("L") + c + ";";
    jobject o = keep(E->GetStaticObjectField(k, E->GetStaticFieldID(k, f, s.c_str())));
    E->DeleteLocalRef(k);
    return o;
  };
  cBitmap = cls("android/graphics/Bitmap");
  cCanvas = cls("android/graphics/Canvas");
  cPaint = cls("android/graphics/Paint");
  cPath = cls("android/graphics/Path");
  argb = fixed("android/graphics/Bitmap$Config", "ARGB_8888");
  FILL = fixed("android/graphics/Paint$Style", "FILL");
  STROKE = fixed("android/graphics/Paint$Style", "STROKE");
  ROUND = fixed("android/graphics/Paint$Cap", "ROUND");
  BUTT = fixed("android/graphics/Paint$Cap", "BUTT");
  JOIN = fixed("android/graphics/Paint$Join", "ROUND");
  MITER = fixed("android/graphics/Paint$Join", "MITER");
  CW = fixed("android/graphics/Path$Direction", "CW");
  {
    jclass x = E->FindClass("android/graphics/PorterDuffXfermode");
    jmethodID m = E->GetMethodID(x, "<init>", "(Landroid/graphics/PorterDuff$Mode;)V");
    ATOP = keep(E->NewObject(x, m, fixed("android/graphics/PorterDuff$Mode", "SRC_ATOP")));
    OVER = nullptr;
  }
  mBitmap = E->GetStaticMethodID(cBitmap, "createBitmap",
                                 "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
  mRecycle = E->GetMethodID(cBitmap, "recycle", "()V");
  mCanvas = E->GetMethodID(cCanvas, "<init>", "(Landroid/graphics/Bitmap;)V");
  mPaint = E->GetMethodID(cPaint, "<init>", "(I)V");
  mPath = E->GetMethodID(cPath, "<init>", "()V");
  auto cv = [](const char* n, const char* s) { return E->GetMethodID(cCanvas, n, s); };
  auto pt = [](const char* n, const char* s) { return E->GetMethodID(cPaint, n, s); };
  auto pa = [](const char* n, const char* s) { return E->GetMethodID(cPath, n, s); };
  mSave = cv("save", "()I");
  mRestore = cv("restore", "()V");
  mClip = cv("clipRect", "(FFFF)Z");
  mMove = cv("translate", "(FF)V");
  mTurn = cv("rotate", "(F)V");
  mGrow = cv("scale", "(FF)V");
  mDraw = cv("drawPath", "(Landroid/graphics/Path;Landroid/graphics/Paint;)V");
  mText = cv("drawText", "(Ljava/lang/String;FFLandroid/graphics/Paint;)V");
  mReset = pa("rewind", "()V");
  mTo = pa("moveTo", "(FF)V");
  mLine = pa("lineTo", "(FF)V");
  mBend = pa("quadTo", "(FFFF)V");
  mCurve = pa("cubicTo", "(FFFFFF)V");
  mRing = pa("addCircle", "(FFFLandroid/graphics/Path$Direction;)V");
  mClose = pa("close", "()V");
  mColour = pt("setColor", "(I)V");
  mWidth = pt("setStrokeWidth", "(F)V");
  mStyle = pt("setStyle", "(Landroid/graphics/Paint$Style;)V");
  mMode = pt("setXfermode", "(Landroid/graphics/Xfermode;)Landroid/graphics/Xfermode;");
  mCap = pt("setStrokeCap", "(Landroid/graphics/Paint$Cap;)V");
  mJoin = pt("setStrokeJoin", "(Landroid/graphics/Paint$Join;)V");
  mMiter = pt("setStrokeMiter", "(F)V");
  mSize = pt("setTextSize", "(F)V");
  mFace = pt("setTypeface", "(Landroid/graphics/Typeface;)Landroid/graphics/Typeface;");
  mWide = pt("measureText", "(Ljava/lang/String;)F");
  {
    jclass t = E->FindClass("android/graphics/Typeface");
    jmethodID m = E->GetStaticMethodID(t, "create", "(Ljava/lang/String;I)Landroid/graphics/Typeface;");
    jstring s = E->NewStringUTF("sans-serif-condensed");
    for (int b = 0; b < 2; b++) faces[b] = keep(E->CallStaticObjectMethod(t, m, s, b));
    E->DeleteLocalRef(s);
    E->DeleteLocalRef(t);
  }
  ruler = keep(E->NewObject(cPaint, mPaint, 129));
  if (E->ExceptionCheck()) {
    E->ExceptionDescribe();
    std::abort();
  }
}

Pen::Pen(int w, int h) : w(w), h(h) {
  bitmap = keep(E->CallStaticObjectMethod(cBitmap, mBitmap, w, h, argb));
  canvas = keep(E->NewObject(cCanvas, mCanvas, bitmap));
  paint = keep(E->NewObject(cPaint, mPaint, 129));
  path = keep(E->NewObject(cPath, mPath));
  E->CallVoidMethod(paint, mMiter, 10.f);
}  // 129: smooth edges, letters placed between points

Pen::~Pen() {
  E->CallVoidMethod(bitmap, mRecycle);
  for (jobject o : {bitmap, canvas, paint, path}) E->DeleteGlobalRef(o);
}

void Pen::save() {
  E->CallIntMethod(canvas, mSave);
}

void Pen::restore() {
  E->CallVoidMethod(canvas, mRestore);
}

void Pen::clip(double x, double y, double W, double H) {
  E->CallBooleanMethod(canvas, mClip, (float)x, (float)y, (float)(x + W), (float)(y + H));
}

void Pen::move(double x, double y) {
  E->CallVoidMethod(canvas, mMove, (float)x, (float)y);
}

void Pen::turn(double a) {
  E->CallVoidMethod(canvas, mTurn, (float)(a * 180 / PI));
}

void Pen::grow(double x, double y) {
  E->CallVoidMethod(canvas, mGrow, (float)x, (float)y);
}

void Pen::begin() {
  E->CallVoidMethod(path, mReset);
}

void Pen::to(double x, double y) {
  E->CallVoidMethod(path, mTo, (float)x, (float)y);
}

void Pen::line(double x, double y) {
  E->CallVoidMethod(path, mLine, (float)x, (float)y);
}

void Pen::bend(double cx, double cy, double x, double y) {
  E->CallVoidMethod(path, mBend, (float)cx, (float)cy, (float)x, (float)y);
}

void Pen::curve(double a, double b, double c, double d, double x, double y) {
  E->CallVoidMethod(path, mCurve, (float)a, (float)b, (float)c, (float)d, (float)x, (float)y);
}

void Pen::ring(double x, double y, double r) {
  E->CallVoidMethod(path, mRing, (float)x, (float)y, (float)r, CW);
}

void Pen::close() {
  E->CallVoidMethod(path, mClose);
}

void Pen::colour(double r, double g, double b, double a) {
  auto q = [](double v) { return (uint32_t)clampi(iround(v), 0, 255); };
  E->CallVoidMethod(paint, mColour, (jint)(q(a * 255) << 24 | q(r) << 16 | q(g) << 8 | q(b)));
}

void Pen::nib(double width, bool round) {
  E->CallVoidMethod(paint, mWidth, (float)width);
  E->CallVoidMethod(paint, mCap, round ? ROUND : BUTT);
  E->CallVoidMethod(paint, mJoin, round ? JOIN : MITER);
}

void Pen::fill() {
  E->DeleteLocalRef(E->CallObjectMethod(paint, mMode, atop ? ATOP : OVER));
  E->CallVoidMethod(paint, mStyle, FILL);
  E->CallVoidMethod(canvas, mDraw, path, paint);
}

void Pen::stroke() {
  E->DeleteLocalRef(E->CallObjectMethod(paint, mMode, atop ? ATOP : OVER));
  E->CallVoidMethod(paint, mStyle, STROKE);
  E->CallVoidMethod(canvas, mDraw, path, paint);
}

static void face(jobject p, double size, bool bold) {
  E->CallVoidMethod(p, mSize, (float)size);
  E->DeleteLocalRef(E->CallObjectMethod(p, mFace, faces[bold]));
}

void Pen::font(double size, bool bold) {
  face(paint, size, bold);
}

double Pen::wide(const char* t) {
  jstring s = E->NewStringUTF(t);
  float f = E->CallFloatMethod(paint, mWide, s);
  E->DeleteLocalRef(s);
  return f;
}

double Pen::measure(const char* t, double size, bool bold) {
  face(ruler, size, bold);
  jstring s = E->NewStringUTF(t);
  float f = E->CallFloatMethod(ruler, mWide, s);
  E->DeleteLocalRef(s);
  return f;
}

void Pen::write(const char* t, double x, double y) {
  E->CallVoidMethod(paint, mStyle, FILL);
  jstring s = E->NewStringUTF(t);
  E->CallVoidMethod(canvas, mText, s, (float)x, (float)y, paint);
  E->DeleteLocalRef(s);
}

/** An arc as in an SVG path: from (x0, y0) to (x, y) on a circle of radius r. */
static void svgArc(Pen& p, double x0, double y0, double r, bool large, bool sweep, double x, double y) {
  const double dx = (x0 - x) / 2, dy = (y0 - y) / 2, q = dx * dx + dy * dy;
  r = std::max(r, std::sqrt(q));
  const double k = std::sqrt(std::max(0.0, r * r / q - 1)) * (large == sweep ? -1 : 1),
               cx = k * dy + (x0 + x) / 2, cy = -k * dx + (y0 + y) / 2;
  double a = std::atan2(y0 - cy, x0 - cx), b = std::atan2(y - cy, x - cx), d = b - a;
  if (sweep && d < 0) d += TAU;
  if (!sweep && d > 0) d -= TAU;
  const int n = iceil(std::abs(d) / (PI / 2));
  const double s = d / n, t = 4 / 3. * std::tan(s / 4);
  for (int i = 0; i < n; i++, a += s) {
    const double c0 = std::cos(a), s0 = std::sin(a), c1 = std::cos(a + s), s1 = std::sin(a + s);
    p.curve(cx + r * (c0 - t * s0), cy + r * (s0 + t * c0), cx + r * (c1 + t * s1), cy + r * (s1 - t * c1),
            cx + r * c1, cy + r * s1);
  }
}

void Pen::svg(const char* s) {
  double x = 0, y = 0, x0 = 0, y0 = 0;
  char c = 0;
  auto num = [&] {
    while (*s == ' ' || *s == ',') s++;
    char* e;
    double v = strtod(s, &e);
    s = e;
    return v;
  };
  auto more = [&] {
    while (*s == ' ' || *s == ',') s++;
    return *s;
  };
  while (more()) {
    if (isalpha(*s)) c = *s++;
    const bool rel = islower(c);
    const double ox = rel ? x : 0, oy = rel ? y : 0;
    switch (toupper(c)) {
      case 'M':
        x = ox + num();
        y = oy + num();
        to(x0 = x, y0 = y);
        c = rel ? 'l' : 'L';
        break;
      case 'L':
        x = ox + num();
        y = oy + num();
        line(x, y);
        break;
      case 'H':
        x = ox + num();
        line(x, y);
        break;
      case 'V':
        y = oy + num();
        line(x, y);
        break;
      case 'Z':
        close();
        x = x0;
        y = y0;
        break;
      case 'A': {
        const double r = num();
        num();
        num();
        const bool large = num() != 0, sweep = num() != 0;
        const double X = ox + num(), Y = oy + num();
        svgArc(*this, x, y, r, large, sweep, X, Y);
        x = X;
        y = Y;
        break;
      }
      default:
        return;
    }
  }
}

std::vector<uint8_t> Pen::pixels(bool straight) {
  AndroidBitmapInfo i;
  AndroidBitmap_getInfo(E, bitmap, &i);
  void* p;
  AndroidBitmap_lockPixels(E, bitmap, &p);
  std::vector<uint8_t> o(w * h * 4);
  for (int y = 0; y < h; y++) memcpy(&o[y * w * 4], (uint8_t*)p + y * i.stride, w * 4);
  AndroidBitmap_unlockPixels(E, bitmap);
  if (straight)
    for (size_t k = 0; k < o.size(); k += 4)
      if (int a = o[k + 3]; a && a < 255)
        for (int c = 0; c < 3; c++) o[k + c] = std::min(255, (o[k + c] * 255 + a / 2) / a);
  return o;
}
