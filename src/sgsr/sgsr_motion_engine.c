/*
 * TB710FU Qualcomm GPP/VPP Single-Pass SGSR v1 + Studio Game Visual/HDR Engine + RGB->UBWC_NV12 (v1.1.1)
 * Drop-in replacement for /system_ext/lib64/libMotionEngine.so (ZERO game injection!)
 *
 * SGSR modes (`vendor.gpp.sgsr.enable`):
 *   0 = Bilinear passthrough
 *   1 = SGSR v1 Balanced (edgeSharpness=1.6, edgeThreshold=8/255)
 *   2 = SGSR v1 Sharp    (edgeSharpness=2.4, edgeThreshold=4/255)
 *   3 = SGSR Split A/B   (Left=Bilinear, Right=SGSR Sharp, green divider)
 *   4 = SGSR Split A/B   (Left=Balanced, Right=Sharp, green divider)
 *
 * Visual / HDR presets (`vendor.gpp.hdr.enable`):
 *   0 = Default SDR (bypass, zero extra texture fetches)
 *   1 = Natural HDR     (balanced specular expansion + subtle shadow detail + skin-safe vibrance)
 *   2 = Vivid Clear     (vib=32, shad=12, cont=14, temp=0,   hiso=10, clar=35)
 *   3 = FPS NightVision (vib=12, shad=58, cont=18, temp=0,   hiso=25, clar=45)
 *   4 = Cinema TealOrg  (vib=24, shad=6,  cont=20, temp=-18, hiso=15, clar=18, teal-orange split)
 *   5 = Warm EyeCare    (vib=-4, shad=6,  cont=-6, temp=28,  hiso=40, clar=0)
 *   6 = Custom          (driven by `vendor.gpp.hdr.params`)
 *
 * Optional live fine-tune override (`vendor.gpp.hdr.params`):
 *   Format: "vib,shad,cont,temp,hiso,clar,split"
 *     vib   : -50..100 (skin-protected perceptual vibrance)
 *     shad  : 0..100   (shadow detail lift)
 *     cont  : -30..60  (mid-gray dynamic contrast)
 *     temp  : -50..50  (color temperature: negative=cool/teal-orange, positive=warm/amber)
 *     hiso  : 0..100   (highlight softness / BT.2408 knee)
 *     clar  : 0..100   (4-tap local micro-contrast clarity)
 *     split : 0/1      (universal 50/50 split-screen A/B overlay on any preset)
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

extern int __android_log_print(int prio, const char *tag, const char *fmt, ...);
extern int __system_property_get(const char *name, char *value);
extern void *eglGetCurrentContext(void);
extern void *eglGetProcAddress(const char *procname);
extern int pthread_mutex_lock(void *mutex);
extern int pthread_mutex_unlock(void *mutex);

#define ANDROID_LOG_INFO  4
#define ANDROID_LOG_WARN  5
#define ANDROID_LOG_ERROR 6
#define LOG_TAG "GPP-SGSR-HDR"

#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN,  LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

typedef struct { uint64_t __private[5]; } bionic_mutex_t;
static bionic_mutex_t g_mutex = {{0, 0, 0, 0, 0}};

typedef unsigned int   GLenum;
typedef unsigned char  GLboolean;
typedef unsigned int   GLbitfield;
typedef int            GLint;
typedef int            GLsizei;
typedef unsigned int   GLuint;
typedef float          GLfloat;
typedef char           GLchar;

#define GL_FALSE                  0
#define GL_TRUE                   1
#define GL_TRIANGLES              0x0004
#define GL_TEXTURE_2D             0x0DE1
#define GL_TEXTURE0               0x84C0
#define GL_TEXTURE_MAG_FILTER     0x2800
#define GL_TEXTURE_MIN_FILTER     0x2801
#define GL_TEXTURE_WRAP_S         0x2802
#define GL_TEXTURE_WRAP_T         0x2803
#define GL_LINEAR                 0x2601
#define GL_CLAMP_TO_EDGE          0x812F
#define GL_FRAMEBUFFER            0x8D40
#define GL_COLOR_ATTACHMENT0      0x8CE0
#define GL_VERTEX_SHADER          0x8B31
#define GL_FRAGMENT_SHADER        0x8B30
#define GL_COMPILE_STATUS         0x8B81
#define GL_LINK_STATUS            0x8B82
#define GL_FRAMEBUFFER_BINDING    0x8CA6
#define GL_VIEWPORT               0x0BA2
#define GL_CURRENT_PROGRAM        0x8B8D
#define GL_ACTIVE_TEXTURE         0x84E0
#define GL_TEXTURE_BINDING_2D     0x8069
#define GL_VERTEX_ARRAY_BINDING   0x85B5
#define GL_SCISSOR_TEST           0x0C11
#define GL_DEPTH_TEST             0x0B71
#define GL_BLEND                  0x0BE2
#define GL_CULL_FACE              0x0B44

typedef GLuint    (*PFN_glCreateShader)(GLenum);
typedef void      (*PFN_glShaderSource)(GLuint, GLsizei, const GLchar *const*, const GLint*);
typedef void      (*PFN_glCompileShader)(GLuint);
typedef void      (*PFN_glGetShaderiv)(GLuint, GLenum, GLint*);
typedef void      (*PFN_glGetShaderInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
typedef void      (*PFN_glDeleteShader)(GLuint);
typedef GLuint    (*PFN_glCreateProgram)(void);
typedef void      (*PFN_glAttachShader)(GLuint, GLuint);
typedef void      (*PFN_glLinkProgram)(GLuint);
typedef void      (*PFN_glGetProgramiv)(GLuint, GLenum, GLint*);
typedef void      (*PFN_glGetProgramInfoLog)(GLuint, GLsizei, GLsizei*, GLchar*);
typedef void      (*PFN_glDeleteProgram)(GLuint);
typedef void      (*PFN_glUseProgram)(GLuint);
typedef GLint     (*PFN_glGetUniformLocation)(GLuint, const GLchar*);
typedef void      (*PFN_glUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void      (*PFN_glGenFramebuffers)(GLsizei, GLuint*);
typedef void      (*PFN_glDeleteFramebuffers)(GLsizei, const GLuint*);
typedef void      (*PFN_glBindFramebuffer)(GLenum, GLuint);
typedef void      (*PFN_glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef void      (*PFN_glGenVertexArrays)(GLsizei, GLuint*);
typedef void      (*PFN_glDeleteVertexArrays)(GLsizei, const GLuint*);
typedef void      (*PFN_glBindVertexArray)(GLuint);
typedef void      (*PFN_glActiveTexture)(GLenum);
typedef void      (*PFN_glBindTexture)(GLenum, GLuint);
typedef void      (*PFN_glTexParameteri)(GLenum, GLenum, GLint);
typedef void      (*PFN_glViewport)(GLint, GLint, GLsizei, GLsizei);
typedef void      (*PFN_glDrawArrays)(GLenum, GLint, GLsizei);
typedef void      (*PFN_glGetIntegerv)(GLenum, GLint*);
typedef GLboolean (*PFN_glIsEnabled)(GLenum);
typedef void      (*PFN_glEnable)(GLenum);
typedef void      (*PFN_glDisable)(GLenum);

typedef struct {
    bool loaded;
    PFN_glCreateShader           CreateShader;
    PFN_glShaderSource           ShaderSource;
    PFN_glCompileShader          CompileShader;
    PFN_glGetShaderiv            GetShaderiv;
    PFN_glGetShaderInfoLog       GetShaderInfoLog;
    PFN_glDeleteShader           DeleteShader;
    PFN_glCreateProgram          CreateProgram;
    PFN_glAttachShader           AttachShader;
    PFN_glLinkProgram            LinkProgram;
    PFN_glGetProgramiv           GetProgramiv;
    PFN_glGetProgramInfoLog      GetProgramInfoLog;
    PFN_glDeleteProgram          DeleteProgram;
    PFN_glUseProgram             UseProgram;
    PFN_glGetUniformLocation     GetUniformLocation;
    PFN_glUniform4f              Uniform4f;
    PFN_glGenFramebuffers        GenFramebuffers;
    PFN_glDeleteFramebuffers     DeleteFramebuffers;
    PFN_glBindFramebuffer        BindFramebuffer;
    PFN_glFramebufferTexture2D   FramebufferTexture2D;
    PFN_glGenVertexArrays        GenVertexArrays;
    PFN_glDeleteVertexArrays     DeleteVertexArrays;
    PFN_glBindVertexArray        BindVertexArray;
    PFN_glActiveTexture          ActiveTexture;
    PFN_glBindTexture            BindTexture;
    PFN_glTexParameteri          TexParameteri;
    PFN_glViewport               Viewport;
    PFN_glDrawArrays             DrawArrays;
    PFN_glGetIntegerv            GetIntegerv;
    PFN_glIsEnabled              IsEnabled;
    PFN_glEnable                 Enable;
    PFN_glDisable                Disable;
} GlApi;

static GlApi g_gl = {0};

#define LOAD_GL(name) do { \
    g_gl.name = (PFN_gl##name)eglGetProcAddress("gl" #name); \
    if (!g_gl.name) { ALOGE("Failed to load gl%s", #name); return false; } \
} while (0)

static bool load_gl_api(void) {
    if (g_gl.loaded) return true;
    LOAD_GL(CreateShader);
    LOAD_GL(ShaderSource);
    LOAD_GL(CompileShader);
    LOAD_GL(GetShaderiv);
    LOAD_GL(GetShaderInfoLog);
    LOAD_GL(DeleteShader);
    LOAD_GL(CreateProgram);
    LOAD_GL(AttachShader);
    LOAD_GL(LinkProgram);
    LOAD_GL(GetProgramiv);
    LOAD_GL(GetProgramInfoLog);
    LOAD_GL(DeleteProgram);
    LOAD_GL(UseProgram);
    LOAD_GL(GetUniformLocation);
    LOAD_GL(Uniform4f);
    LOAD_GL(GenFramebuffers);
    LOAD_GL(DeleteFramebuffers);
    LOAD_GL(BindFramebuffer);
    LOAD_GL(FramebufferTexture2D);
    LOAD_GL(GenVertexArrays);
    LOAD_GL(DeleteVertexArrays);
    LOAD_GL(BindVertexArray);
    LOAD_GL(ActiveTexture);
    LOAD_GL(BindTexture);
    LOAD_GL(TexParameteri);
    LOAD_GL(Viewport);
    LOAD_GL(DrawArrays);
    LOAD_GL(GetIntegerv);
    LOAD_GL(IsEnabled);
    LOAD_GL(Enable);
    LOAD_GL(Disable);
    g_gl.loaded = true;
    return true;
}

static const char *kFullscreenVS =
    "#version 320 es\n"
    "out highp vec2 vUV;\n"
    "void main() {\n"
    "    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0,\n"
    "                  (gl_VertexID == 2) ? 3.0 : -1.0);\n"
    "    gl_Position = vec4(p, 0.0, 1.0);\n"
    "    vUV = (p + 1.0) * 0.5;\n"
    "}\n";

/*
 * uParams: x=sgsrMode, y=edgeSharpness, z=edgeThreshold, w=hdrActive(0=off, 1=full, 2=split A/B)
 * uHdrA  : x=vibrance(-0.5..1.0), y=shadowLift(0..1.0), z=contrast(-0.3..0.6), w=temperature(-1.0..1.0)
 * uHdrB  : x=highlightSoft(0..1.0), y=clarity(0..1.0), z=cinemaSplitTone(0/1), w=hdrBoost(0..1.0)
 */
static const char *kSgsrRgbToYuvFS =
    "#version 320 es\n"
    "#extension GL_EXT_YUV_target : require\n"
    "precision mediump float;\n"
    "precision highp int;\n"
    "layout(binding = 0) uniform sampler2D uSrc;\n"
    "uniform highp vec4 uParams;\n"
    "uniform highp vec4 uHdrA;\n"
    "uniform highp vec4 uHdrB;\n"
    "in highp vec2 vUV;\n"
    "layout(yuv) out vec3 outYuv;\n"
    "\n"
    "mediump float fastLanczos2(mediump float x) {\n"
    "    mediump float wA = x - 4.0;\n"
    "    mediump float wB = x * wA - wA;\n"
    "    wA *= wA;\n"
    "    return wB * wA;\n"
    "}\n"
    "\n"
    "mediump vec2 weightY(mediump float dx, mediump float dy, mediump float c, mediump vec3 data) {\n"
    "    mediump float std = data.x;\n"
    "    mediump vec2 dir = data.yz;\n"
    "    mediump float edgeDis = (dx * dir.y) + (dy * dir.x);\n"
    "    mediump float x = (((dx * dx) + (dy * dy)) + ((edgeDis * edgeDis) * ((clamp(((c * c) * std), 0.0, 1.0) * 0.7) - 1.0)));\n"
    "    mediump float w = fastLanczos2(x);\n"
    "    return vec2(w, w * c);\n"
    "}\n"
    "\n"
    "mediump vec2 edgeDirection(mediump vec4 left, mediump vec4 right) {\n"
    "    mediump vec2 dir;\n"
    "    mediump float RxLz = (right.x + (-left.z));\n"
    "    mediump float RwLy = (right.w + (-left.y));\n"
    "    mediump vec2 delta;\n"
    "    delta.x = (RxLz + RwLy);\n"
    "    delta.y = (RxLz + (-RwLy));\n"
    "    mediump float lengthInv = inversesqrt((delta.x * delta.x + 3.075740e-05) + (delta.y * delta.y));\n"
    "    dir.x = (delta.x * lengthInv);\n"
    "    dir.y = (delta.y * lengthInv);\n"
    "    return dir;\n"
    "}\n"
    "\n"
    "mediump vec3 runSGSR(highp vec2 uv, mediump float edgeSharpness, mediump float edgeThreshold) {\n"
    "    highp vec2 srcSize = vec2(textureSize(uSrc, 0));\n"
    "    highp vec2 invSize = 1.0 / srcSize;\n"
    "    mediump vec3 baseColor = texture(uSrc, uv).rgb;\n"
    "\n"
    "    highp vec2 imgCoord = uv * srcSize + vec2(-0.5, 0.5);\n"
    "    highp vec2 imgCoordPixel = floor(imgCoord);\n"
    "    highp vec2 coord = imgCoordPixel * invSize;\n"
    "    mediump vec2 pl = imgCoord - imgCoordPixel;\n"
    "\n"
    "    mediump vec4 left  = textureGather(uSrc, coord, 1);\n"
    "    mediump float edgeVote = abs(left.z - left.y) + abs(baseColor.g - left.y) + abs(baseColor.g - left.z);\n"
    "    if (edgeVote > edgeThreshold) {\n"
    "        coord.x += invSize.x;\n"
    "        mediump vec4 right = textureGather(uSrc, coord + vec2(invSize.x, 0.0), 1);\n"
    "        mediump vec4 upDown;\n"
    "        upDown.xy = textureGather(uSrc, coord + vec2(0.0, -invSize.y), 1).wz;\n"
    "        upDown.zw = textureGather(uSrc, coord + vec2(0.0,  invSize.y), 1).yx;\n"
    "\n"
    "        mediump float mean = (left.y + left.z + right.x + right.w) * 0.25;\n"
    "        left   -= vec4(mean);\n"
    "        right  -= vec4(mean);\n"
    "        upDown -= vec4(mean);\n"
    "\n"
    "        mediump float sum = (((((abs(left.x) + abs(left.y)) + abs(left.z)) + abs(left.w)) +\n"
    "                            (((abs(right.x) + abs(right.y)) + abs(right.z)) + abs(right.w))) +\n"
    "                            (((abs(upDown.x) + abs(upDown.y)) + abs(upDown.z)) + abs(upDown.w)));\n"
    "        mediump float sumMean = 1.014185e+01 / max(sum, 1.0e-5);\n"
    "        mediump float std = sumMean * sumMean;\n"
    "        mediump vec3 data = vec3(std, edgeDirection(left, right));\n"
    "\n"
    "        mediump vec2 aWY = vec2(0.0);\n"
    "        aWY += weightY(pl.x,       pl.y + 1.0, upDown.x, data);\n"
    "        aWY += weightY(pl.x - 1.0, pl.y + 1.0, upDown.y, data);\n"
    "        aWY += weightY(pl.x - 1.0, pl.y - 2.0, upDown.z, data);\n"
    "        aWY += weightY(pl.x,       pl.y - 2.0, upDown.w, data);\n"
    "        aWY += weightY(pl.x + 1.0, pl.y - 1.0, left.x,   data);\n"
    "        aWY += weightY(pl.x,       pl.y - 1.0, left.y,   data);\n"
    "        aWY += weightY(pl.x,       pl.y,       left.z,   data);\n"
    "        aWY += weightY(pl.x + 1.0, pl.y,       left.w,   data);\n"
    "        aWY += weightY(pl.x - 1.0, pl.y - 1.0, right.x,  data);\n"
    "        aWY += weightY(pl.x - 2.0, pl.y - 1.0, right.y,  data);\n"
    "        aWY += weightY(pl.x - 2.0, pl.y,       right.z,  data);\n"
    "        aWY += weightY(pl.x - 1.0, pl.y,       right.w,  data);\n"
    "\n"
    "        mediump float finalY = aWY.y / max(abs(aWY.x), 1.0e-4) * sign(aWY.x);\n"
    "        mediump float max4 = max(max(left.y, left.z), max(right.x, right.w));\n"
    "        mediump float min4 = min(min(left.y, left.z), min(right.x, right.w));\n"
    "        finalY = clamp(edgeSharpness * finalY, min4, max4);\n"
    "        mediump float deltaY = clamp(finalY + mean - baseColor.g, -0.25, 0.25);\n"
    "        baseColor = clamp(baseColor + vec3(deltaY), 0.0, 1.0);\n"
    "    }\n"
    "    return baseColor;\n"
    "}\n"
    "\n"
    "mediump vec3 applyStudioVisual(mediump vec3 srgb, highp vec2 uv) {\n"
    "    mediump float vib     = uHdrA.x;\n"
    "    mediump float shad    = uHdrA.y;\n"
    "    mediump float cont    = uHdrA.z;\n"
    "    mediump float temp    = uHdrA.w;\n"
    "    mediump float hiso    = uHdrB.x;\n"
    "    mediump float clar    = uHdrB.y;\n"
    "    mediump float cinema  = uHdrB.z;\n"
    "    mediump float hdrBst  = uHdrB.w;\n"
    "\n"
    "    mediump vec3 lin = pow(max(srgb, vec3(0.0)), vec3(2.2));\n"
    "    mediump float y = dot(lin, vec3(0.2126, 0.7152, 0.0722));\n"
    "\n"
    "    // 1. Wide-kernel (6.5px) halo-free dehaze & local micro-contrast clarity\n"
    "    mediump float localRatio = 1.0;\n"
    "    if (clar > 0.01) {\n"
    "        highp vec2 d = (1.0 / vec2(textureSize(uSrc, 0))) * 6.5;\n"
    "        mediump vec3 locRgb = 0.25 * (\n"
    "            texture(uSrc, uv + vec2( d.x,  d.y)).rgb +\n"
    "            texture(uSrc, uv + vec2(-d.x,  d.y)).rgb +\n"
    "            texture(uSrc, uv + vec2( d.x, -d.y)).rgb +\n"
    "            texture(uSrc, uv + vec2(-d.x, -d.y)).rgb);\n"
    "        mediump float yLoc = dot(pow(max(locRgb, vec3(0.0)), vec3(2.2)), vec3(0.2126, 0.7152, 0.0722));\n"
    "        localRatio = clamp(pow((y + 0.025) / (yLoc + 0.025), clar * 1.15), 0.65, 1.55);\n"
    "    }\n"
    "\n"
    "    // 2. Non-canceling shadow lift (exponentially weighted to darks; huge visibility gain in FPS mode)\n"
    "    mediump float yShad = y;\n"
    "    if (shad > 0.005 && y > 0.0002) {\n"
    "        mediump float shPow = clamp(1.0 - shad * 0.62, 0.36, 1.0);\n"
    "        mediump float lifted = pow(max(y, 1.0e-5), shPow);\n"
    "        mediump float shMask = exp(-y * 3.2) * smoothstep(0.0002, 0.008, y);\n"
    "        yShad = mix(y, lifted, shMask);\n"
    "    }\n"
    "\n"
    "    // 3. Dehaze black-point anchor + dynamic contrast + mid-high HDR luminance expansion\n"
    "    mediump float yBase = max(yShad * localRatio, 1.0e-5);\n"
    "    mediump float gammaRaw = clamp(1.0 + cont * 1.35, 0.65, 1.85);\n"
    "    // Protect lifted shadows from being re-crushed by positive contrast\n"
    "    mediump float darkProtect = shad * 0.65 * (1.0 - smoothstep(0.02, 0.25, yBase));\n"
    "    mediump float gammaC = mix(gammaRaw, 1.0, clamp(darkProtect, 0.0, 0.75));\n"
    "    mediump float yEnh = 0.22 * pow(yBase / 0.22, gammaC);\n"
    "\n"
    "    // Perceptual HDR specular punch (strongest in 0.20..0.85 mid-highlights)\n"
    "    if (hdrBst > 0.01) {\n"
    "        mediump float hiMask = smoothstep(0.15, 0.72, yEnh);\n"
    "        yEnh *= (1.0 + hdrBst * 0.58 * hiMask * (1.0 - hiso * 0.32));\n"
    "    }\n"
    "\n"
    "    // 4. High-knee soft highlight shoulder (preserves punch up to ~0.86; softens glare in EyeCare)\n"
    "    mediump float knee = clamp(0.88 - hiso * 0.28, 0.54, 0.90);\n"
    "    mediump float yOut = yEnh;\n"
    "    if (yEnh > knee) {\n"
    "        mediump float d = yEnh - knee;\n"
    "        mediump float span = max(1.0 - knee, 0.05);\n"
    "        mediump float mapped = knee + (span * d) / (span + d * (0.80 + hiso * 0.85));\n"
    "        yOut = min(mapped, 1.0);\n"
    "    }\n"
    "    // Gentle peak-white paper dimming only when EyeCare (high hiso + warm temp)\n"
    "    if (temp > 0.35 && hiso > 0.30 && hdrBst < 0.05) {\n"
    "        yOut *= (1.0 - hiso * 0.16);\n"
    "    }\n"
    "\n"
    "    mediump vec3 outLin = lin * (yOut / max(y, 1.0e-4));\n"
    "    mediump float peak = max(outLin.r, max(outLin.g, outLin.b));\n"
    "    if (peak > 1.0) {\n"
    "        mediump float desat = clamp((peak - 1.0) / max(peak, 1.0), 0.0, 0.32);\n"
    "        outLin = mix(outLin / peak, vec3(clamp(yOut, 0.0, 1.0)), desat);\n"
    "    }\n"
    "\n"
    "    // 5. Hollywood Teal-Orange split toning (Cinema HDR) + high-impact Color Temperature\n"
    "    if (cinema > 0.5) {\n"
    "        mediump float wShad = 1.0 - smoothstep(0.04, 0.45, yOut);\n"
    "        mediump float wHigh = smoothstep(0.28, 0.82, yOut);\n"
    "        mediump vec3 tealTint = vec3(0.76, 1.04, 1.24);\n"
    "        mediump vec3 warmTint = vec3(1.22, 1.03, 0.74);\n"
    "        outLin *= mix(vec3(1.0), tealTint, wShad * 0.92);\n"
    "        outLin *= mix(vec3(1.0), warmTint, wHigh * 0.92);\n"
    "    }\n"
    "    if (abs(temp) > 0.01) {\n"
    "        mediump vec3 wb = (temp >= 0.0)\n"
    "            ? vec3(1.0 + temp * 0.30, 1.0 + temp * 0.05, max(0.35, 1.0 - temp * 0.62))\n"
    "            : vec3(max(0.55, 1.0 + temp * 0.38), 1.0 - temp * 0.04, 1.0 - temp * 0.40);\n"
    "        outLin *= wb;\n"
    "    }\n"
    "\n"
    "    // 6. Back to sRGB + P3-like wide-gamut feel & skin-protected vibrant color pop\n"
    "    mediump vec3 res = pow(clamp(outLin, 0.0, 1.0), vec3(1.0 / 2.2));\n"
    "    if (abs(vib) > 0.005) {\n"
    "        mediump float maxC = max(res.r, max(res.g, res.b));\n"
    "        mediump float minC = min(res.r, min(res.g, res.b));\n"
    "        mediump float sat = (maxC - minC) / max(maxC, 1.0e-4);\n"
    "        mediump float skin = clamp((res.r - res.g) * 5.0, 0.0, 1.0)\n"
    "                           * clamp((res.g - res.b) * 5.0, 0.0, 1.0)\n"
    "                           * (1.0 - smoothstep(0.28, 0.52, res.r - res.g));\n"
    "        mediump float vAmt = (vib >= 0.0)\n"
    "            ? (vib * 1.65 * (1.0 - sat * 0.38) * (1.0 - skin * 0.42))\n"
    "            : (vib * 1.10);\n"
    "        mediump float lumaS = dot(res, vec3(0.2126, 0.7152, 0.0722));\n"
    "        res = clamp(mix(vec3(lumaS), res, 1.0 + vAmt), 0.0, 1.0);\n"
    "    }\n"
    "    return res;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    int mode = int(uParams.x + 0.5);\n"
    "    int hdrAct = int(uParams.w + 0.5);\n"
    "    mediump vec3 rgb;\n"
    "    if (mode == 0) {\n"
    "        rgb = texture(uSrc, vUV).rgb;\n"
    "    } else if (mode == 3) {\n"
    "        if (abs(vUV.x - 0.5) < 0.0008) {\n"
    "            rgb = vec3(0.0, 1.0, 0.2);\n"
    "        } else if (vUV.x < 0.5) {\n"
    "            rgb = texture(uSrc, vUV).rgb;\n"
    "        } else {\n"
    "            rgb = runSGSR(vUV, 2.4, 4.0 / 255.0);\n"
    "        }\n"
    "    } else if (mode == 4) {\n"
    "        if (abs(vUV.x - 0.5) < 0.0008) {\n"
    "            rgb = vec3(0.0, 1.0, 0.2);\n"
    "        } else if (vUV.x < 0.5) {\n"
    "            rgb = runSGSR(vUV, 1.6, 8.0 / 255.0);\n"
    "        } else {\n"
    "            rgb = runSGSR(vUV, 2.4, 4.0 / 255.0);\n"
    "        }\n"
    "    } else {\n"
    "        rgb = runSGSR(vUV, uParams.y, uParams.z);\n"
    "    }\n"
    "\n"
    "    if (hdrAct == 2) {\n"
    "        if (abs(vUV.x - 0.5) < 0.0009) {\n"
    "            rgb = vec3(0.98, 0.47, 0.18);\n"
    "        } else if (vUV.x >= 0.5) {\n"
    "            rgb = applyStudioVisual(rgb, vUV);\n"
    "        }\n"
    "    } else if (hdrAct == 1) {\n"
    "        rgb = applyStudioVisual(rgb, vUV);\n"
    "    }\n"
    "\n"
    "    outYuv = rgb_2_yuv(rgb, itu_709);\n"
    "}\n";

static const char *kCopyYuvFS =
    "#version 320 es\n"
    "#extension GL_EXT_YUV_target : require\n"
    "precision mediump float;\n"
    "layout(binding = 0) uniform sampler2D uSrc;\n"
    "in highp vec2 vUV;\n"
    "layout(yuv) out vec3 outYuv;\n"
    "void main() {\n"
    "    outYuv = texture(uSrc, vUV).rgb;\n"
    "}\n";

typedef struct {
    void     *eglCtx;
    GLuint    fbo;
    GLuint    vao;
    GLuint    progRgbToYuv;
    GLint     locParams;
    GLint     locHdrA;
    GLint     locHdrB;
    GLuint    progCopyYuv;
    uint32_t  frameCount;
    int       cachedMode;
    float     cachedSharp;
    float     cachedThresh;
    int       cachedHdr;
    int       hdrAct;
    float     vib, shad, cont, temp, hiso, clar, cinema, hdrBst;
} EngineState;

static EngineState g_st = {0, 0, 0, 0, -1, -1, -1, 0, 0, 1, 1.6f, 8.0f / 255.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int parse_csv_ints(const char *s, int *out, int maxCount) {
    if (!s || !s[0]) return 0;
    int cnt = 0;
    const char *p = s;
    while (*p && cnt < maxCount) {
        while (*p == ' ' || *p == '\t') p++;
        int sign = 1;
        if (*p == '-') { sign = -1; p++; }
        else if (*p == '+') { p++; }
        if (*p < '0' || *p > '9') break;
        int val = 0;
        while (*p >= '0' && *p <= '9') {
            val = val * 10 + (*p - '0');
            p++;
        }
        out[cnt++] = sign * val;
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
    return cnt;
}

static GLuint compile_shader(GLenum type, const char *src) {
    GLuint sh = g_gl.CreateShader(type);
    if (!sh) return 0;
    g_gl.ShaderSource(sh, 1, &src, NULL);
    g_gl.CompileShader(sh);
    GLint ok = 0;
    g_gl.GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        GLsizei len = 0;
        g_gl.GetShaderInfoLog(sh, (GLsizei)(sizeof(log) - 1), &len, log);
        log[len < 512 ? len : 511] = '\0';
        ALOGE("Shader compile error (type=0x%x): %s", type, log);
        g_gl.DeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint link_program(const char *vsSrc, const char *fsSrc) {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vsSrc);
    if (!vs) return 0;
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fsSrc);
    if (!fs) {
        g_gl.DeleteShader(vs);
        return 0;
    }
    GLuint prog = g_gl.CreateProgram();
    g_gl.AttachShader(prog, vs);
    g_gl.AttachShader(prog, fs);
    g_gl.LinkProgram(prog);
    g_gl.DeleteShader(vs);
    g_gl.DeleteShader(fs);
    GLint ok = 0;
    g_gl.GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        GLsizei len = 0;
        g_gl.GetProgramInfoLog(prog, (GLsizei)(sizeof(log) - 1), &len, log);
        log[len < 512 ? len : 511] = '\0';
        ALOGE("Program link error: %s", log);
        g_gl.DeleteProgram(prog);
        return 0;
    }
    return prog;
}

static void destroy_gl_resources_locked(void) {
    if (g_gl.loaded && eglGetCurrentContext() != NULL && g_st.eglCtx == eglGetCurrentContext()) {
        if (g_st.progRgbToYuv) g_gl.DeleteProgram(g_st.progRgbToYuv);
        if (g_st.progCopyYuv)  g_gl.DeleteProgram(g_st.progCopyYuv);
        if (g_st.fbo)          g_gl.DeleteFramebuffers(1, &g_st.fbo);
        if (g_st.vao)          g_gl.DeleteVertexArrays(1, &g_st.vao);
    }
    g_st.eglCtx       = NULL;
    g_st.fbo          = 0;
    g_st.vao          = 0;
    g_st.progRgbToYuv = 0;
    g_st.locParams    = -1;
    g_st.locHdrA      = -1;
    g_st.locHdrB      = -1;
    g_st.progCopyYuv  = 0;
}

static bool ensure_gl_ready_locked(void) {
    void *ctx = eglGetCurrentContext();
    if (!ctx) return false;
    if (!load_gl_api()) return false;
    if (g_st.eglCtx == ctx && g_st.progRgbToYuv && g_st.fbo && g_st.vao) {
        return true;
    }
    if (g_st.eglCtx != NULL) destroy_gl_resources_locked();

    g_gl.GenFramebuffers(1, &g_st.fbo);
    g_gl.GenVertexArrays(1, &g_st.vao);
    g_st.progRgbToYuv = link_program(kFullscreenVS, kSgsrRgbToYuvFS);
    g_st.progCopyYuv  = link_program(kFullscreenVS, kCopyYuvFS);
    if (!g_st.fbo || !g_st.vao || !g_st.progRgbToYuv || !g_st.progCopyYuv) {
        destroy_gl_resources_locked();
        return false;
    }
    g_st.locParams = g_gl.GetUniformLocation(g_st.progRgbToYuv, "uParams");
    g_st.locHdrA   = g_gl.GetUniformLocation(g_st.progRgbToYuv, "uHdrA");
    g_st.locHdrB   = g_gl.GetUniformLocation(g_st.progRgbToYuv, "uHdrB");
    g_st.eglCtx = ctx;
    g_st.frameCount = 0;
    ALOGI("SGSR v1 + Studio GameHDR v1.1.2 pipeline initialized (ctx=%p)", ctx);
    return true;
}

static void refresh_props_locked(void) {
    char buf[92];
    buf[0] = '\0';
    int n = __system_property_get("vendor.gpp.sgsr.enable", buf);
    int mode = 1;
    if (n > 0 && buf[0] >= '0' && buf[0] <= '4') mode = (int)(buf[0] - '0');
    float sharp = (mode == 2 || mode == 3) ? 2.4f : 1.6f;
    float thresh = (mode == 2 || mode == 3) ? (4.0f / 255.0f) : (8.0f / 255.0f);
    if (mode != g_st.cachedMode) {
        ALOGI("SGSR mode: %d -> %d", g_st.cachedMode, mode);
    }
    g_st.cachedMode   = mode;
    g_st.cachedSharp  = sharp;
    g_st.cachedThresh = thresh;

    buf[0] = '\0';
    n = __system_property_get("vendor.gpp.hdr.enable", buf);
    int hdr = 0;
    if (n > 0 && buf[0] >= '0' && buf[0] <= '6') hdr = (int)(buf[0] - '0');

    /* Built-in Studio GameHDR presets (distinct perceptual dynamic range & grading) */
    int vib = 0, shad = 0, cont = 0, temp = 0, hiso = 0, clar = 0, split = 0;
    float cinema = 0.0f, hdrBst = 0.0f;
    if (hdr == 1) { /* 自然 HDR */
        vib = 24; shad = 16; cont = 16; temp = 0; hiso = 14; clar = 28; hdrBst = 0.85f;
    } else if (hdr == 2) { /* 鲜艳通透 */
        vib = 42; shad = 14; cont = 20; temp = 0; hiso = 8; clar = 44; hdrBst = 0.95f;
    } else if (hdr == 3) { /* 暗区夜视 FPS */
        vib = 14; shad = 68; cont = 18; temp = 0; hiso = 22; clar = 55; hdrBst = 0.35f;
    } else if (hdr == 4) { /* 电影青橙 HDR */
        vib = 28; shad = 8; cont = 26; temp = -16; hiso = 14; clar = 26; cinema = 1.0f; hdrBst = 0.95f;
    } else if (hdr == 5) { /* 暖纸护眼 */
        vib = -10; shad = 10; cont = -10; temp = 34; hiso = 48; clar = 0; hdrBst = 0.0f;
    } else if (hdr == 6) { /* 自定义 */
        hdrBst = 0.75f;
    }

    /* Optional fine-tune CSV override: "vib,shad,cont,temp,hiso,clar,split" */
    char pbuf[92];
    pbuf[0] = '\0';
    int pn = __system_property_get("vendor.gpp.hdr.params", pbuf);
    if (pn > 0 && hdr > 0) {
        int vals[7] = {0};
        int cnt = parse_csv_ints(pbuf, vals, 7);
        if (cnt >= 6) {
            vib  = clamp_int(vals[0], -50, 100);
            shad = clamp_int(vals[1], 0, 100);
            cont = clamp_int(vals[2], -30, 60);
            temp = clamp_int(vals[3], -50, 50);
            hiso = clamp_int(vals[4], 0, 100);
            clar = clamp_int(vals[5], 0, 100);
            if (cnt >= 7) split = (vals[6] != 0) ? 1 : 0;
        }
    }

    if (hdr != g_st.cachedHdr) {
        ALOGI("GameHDR preset: %d -> %d (vib=%d shad=%d cont=%d temp=%d hiso=%d clar=%d split=%d)",
              g_st.cachedHdr, hdr, vib, shad, cont, temp, hiso, clar, split);
    }
    g_st.cachedHdr = hdr;
    g_st.hdrAct    = (hdr == 0) ? 0 : (split ? 2 : 1);
    g_st.vib       = (float)vib / 100.0f;
    g_st.shad      = (float)shad / 100.0f;
    g_st.cont      = (float)cont / 100.0f;
    g_st.temp      = (float)temp / 50.0f;
    g_st.hiso      = (float)hiso / 100.0f;
    g_st.clar      = (float)clar / 100.0f;
    g_st.cinema    = cinema;
    g_st.hdrBst    = hdrBst;
}

static bool run_pass_locked(GLuint srcTex, GLuint dstTex, uint32_t dstW, uint32_t dstH, bool isRgbToYuv) {
    if (!ensure_gl_ready_locked()) return false;
    if (!srcTex || !dstTex || dstW == 0 || dstH == 0) return false;

    if (isRgbToYuv && (g_st.frameCount % 15 == 0)) {
        refresh_props_locked();
    }
    g_st.frameCount++;

    GLint prevFbo = 0, prevProg = 0, prevVao = 0, prevActTex = GL_TEXTURE0, prevTex2D = 0;
    GLint prevVp[4] = {0, 0, 0, 0};
    g_gl.GetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    g_gl.GetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
    g_gl.GetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVao);
    g_gl.GetIntegerv(GL_ACTIVE_TEXTURE, &prevActTex);
    g_gl.GetIntegerv(GL_VIEWPORT, prevVp);
    GLboolean wasScissor = g_gl.IsEnabled(GL_SCISSOR_TEST);
    GLboolean wasDepth   = g_gl.IsEnabled(GL_DEPTH_TEST);
    GLboolean wasBlend   = g_gl.IsEnabled(GL_BLEND);
    GLboolean wasCull    = g_gl.IsEnabled(GL_CULL_FACE);

    g_gl.ActiveTexture(GL_TEXTURE0);
    g_gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex2D);

    g_gl.BindFramebuffer(GL_FRAMEBUFFER, g_st.fbo);
    g_gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dstTex, 0);

    if (wasScissor) g_gl.Disable(GL_SCISSOR_TEST);
    if (wasDepth)   g_gl.Disable(GL_DEPTH_TEST);
    if (wasBlend)   g_gl.Disable(GL_BLEND);
    if (wasCull)    g_gl.Disable(GL_CULL_FACE);

    g_gl.Viewport(0, 0, (GLsizei)dstW, (GLsizei)dstH);
    g_gl.BindTexture(GL_TEXTURE_2D, srcTex);
    g_gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    g_gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    g_gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    g_gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    if (isRgbToYuv) {
        g_gl.UseProgram(g_st.progRgbToYuv);
        if (g_st.locParams >= 0) {
            g_gl.Uniform4f(g_st.locParams,
                           (GLfloat)g_st.cachedMode,
                           g_st.cachedSharp,
                           g_st.cachedThresh,
                           (GLfloat)g_st.hdrAct);
        }
        if (g_st.locHdrA >= 0) {
            g_gl.Uniform4f(g_st.locHdrA, g_st.vib, g_st.shad, g_st.cont, g_st.temp);
        }
        if (g_st.locHdrB >= 0) {
            g_gl.Uniform4f(g_st.locHdrB, g_st.hiso, g_st.clar, g_st.cinema, g_st.hdrBst);
        }
    } else {
        g_gl.UseProgram(g_st.progCopyYuv);
    }

    g_gl.BindVertexArray(g_st.vao);
    g_gl.DrawArrays(GL_TRIANGLES, 0, 3);

    g_gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);

    g_gl.BindVertexArray((GLuint)prevVao);
    g_gl.UseProgram((GLuint)prevProg);
    g_gl.BindTexture(GL_TEXTURE_2D, (GLuint)prevTex2D);
    g_gl.ActiveTexture((GLenum)prevActTex);
    g_gl.BindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
    g_gl.Viewport(prevVp[0], prevVp[1], prevVp[2], prevVp[3]);
    if (wasScissor) g_gl.Enable(GL_SCISSOR_TEST);
    if (wasDepth)   g_gl.Enable(GL_DEPTH_TEST);
    if (wasBlend)   g_gl.Enable(GL_BLEND);
    if (wasCull)    g_gl.Enable(GL_CULL_FACE);

    return true;
}

typedef struct {
    uint32_t texId;
    uint32_t pad[21];
} ME_Image;

#define ME_EXPORT __attribute__((visibility("default")))

ME_EXPORT bool ME_Init(const void *config) {
    (void)config;
    pthread_mutex_lock(&g_mutex);
    bool ok = ensure_gl_ready_locked();
    if (ok) {
        refresh_props_locked();
        ALOGI("ME_Init ok (sgsr=%d, hdr=%d, act=%d)", g_st.cachedMode, g_st.cachedHdr, g_st.hdrAct);
    }
    pthread_mutex_unlock(&g_mutex);
    return ok;
}

ME_EXPORT void ME_Destroy(void) {
    pthread_mutex_lock(&g_mutex);
    destroy_gl_resources_locked();
    ALOGI("ME_Destroy done");
    pthread_mutex_unlock(&g_mutex);
}

ME_EXPORT bool ME_ConvertRgbToYuv(const ME_Image *src, const ME_Image *dst,
                                  uint32_t dstWidth, uint32_t dstHeight) {
    if (!src || !dst) return false;
    pthread_mutex_lock(&g_mutex);
    bool ok = run_pass_locked(src->texId, dst->texId, dstWidth, dstHeight, true);
    pthread_mutex_unlock(&g_mutex);
    return ok;
}

ME_EXPORT bool ME_CopyYuv(const ME_Image *src, const ME_Image *dst,
                          uint32_t dstWidth, uint32_t dstHeight) {
    if (!src || !dst) return false;
    pthread_mutex_lock(&g_mutex);
    bool ok = run_pass_locked(src->texId, dst->texId, dstWidth, dstHeight, false);
    pthread_mutex_unlock(&g_mutex);
    return ok;
}

ME_EXPORT bool ME_GenerateVectorsBidirectional(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    (void)a; (void)b; (void)c; (void)d;
    return false;
}
