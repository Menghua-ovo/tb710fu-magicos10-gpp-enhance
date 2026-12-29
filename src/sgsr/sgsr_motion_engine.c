/*
 * TB710FU Qualcomm GPP/VPP Single-Pass SGSR v1 + Pro GameVisual/HDR Engine + RGB->UBWC_NV12 (v1.1.4)
 * Drop-in replacement for /system_ext/lib64/libMotionEngine.so (ZERO game injection!)
 *
 * v1.1.4 Overhaul:
 *   - Full highp (FP32) color & tone-mapping pipeline (eliminates FP16 banding/blur).
 *   - Pipeline order fixed: highp visual/HDR tone mapping FIRST, then SGSR 12-tap high-frequency
 *     detail deltaY applied LAST with highlight anti-clipping guard (ZERO sharpness loss!).
 *   - Replaced the blurry 6.5px wide-kernel clarity halo with a 1.0px CAS-style anti-ringing
 *     micro-contrast filter with bright-UI protection.
 *   - Replaced aggressive linear power/hdrBst blowout with perceptual UI-protected S-curve
 *     (preserves light-gray UI cards & text readability 100%, zero whiteout) + hue-preserving
 *     soft-knee gamut roll-off + high-saturation (1 - sat^2) vibrance guard.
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
 *   1 = Natural HDR     (vib=16, shad=12, cont=14, temp=0,   hiso=16, clar=18, hdrBst=0.50)
 *   2 = Vivid Clear     (vib=28, shad=10, cont=18, temp=-4,  hiso=12, clar=26, hdrBst=0.62)
 *   3 = FPS NightVision (vib=10, shad=48, cont=10, temp=0,   hiso=18, clar=28, hdrBst=0.25)
 *   4 = Cinema TealOrg  (vib=18, shad=8,  cont=20, temp=-10, hiso=18, clar=16, hdrBst=0.55, teal-orange)
 *   5 = Warm EyeCare    (vib=-8, shad=6,  cont=-6, temp=24,  hiso=38, clar=0,  hdrBst=0.00)
 *   6 = Custom          (driven by `vendor.gpp.hdr.params`)
 *
 * Optional live fine-tune override (`vendor.gpp.hdr.params`):
 *   Format: "vib,shad,cont,temp,hiso,clar,split"
 *     vib   : -50..100 (skin- & high-sat-protected perceptual vibrance)
 *     shad  : 0..100   (true-dark shadow detail lift, zero UI washout)
 *     cont  : -30..60  (UI-protected perceptual S-curve contrast)
 *     temp  : -50..50  (color temperature: negative=cool, positive=warm)
 *     hiso  : 0..100   (smooth highlight shoulder softness)
 *     clar  : 0..100   (1.0px CAS-style halo-free micro-clarity)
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
extern int pthread_cond_timedwait(void *cond, void *mutex, const void *abstime);
extern int clock_gettime(int clk_id, void *tp);
extern int usleep(uint32_t usec);
extern int mprotect(void *addr, size_t len, int prot);
extern int strcmp(const char *a, const char *b);
extern char *strstr(const char *hay, const char *needle);

struct me_elf64_phdr {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
};
struct me_elf64_dyn { int64_t d_tag; uint64_t d_val; };
struct me_elf64_sym { uint32_t st_name; uint8_t st_info, st_other; uint16_t st_shndx; uint64_t st_value, st_size; };
struct me_elf64_rela { uint64_t r_offset, r_info; int64_t r_addend; };
struct me_dl_phdr_info {
    uint64_t dlpi_addr;
    const char *dlpi_name;
    const struct me_elf64_phdr *dlpi_phdr;
    uint16_t dlpi_phnum;
};
struct me_timespec { int64_t tv_sec; int64_t tv_nsec; };
extern int dl_iterate_phdr(int (*cb)(struct me_dl_phdr_info *, size_t, void *), void *data);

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
    "precision highp float;\n"
    "precision highp int;\n"
    "layout(binding = 0) uniform sampler2D uSrc;\n"
    "uniform highp vec4 uParams;\n"
    "uniform highp vec4 uHdrA;\n"
    "uniform highp vec4 uHdrB;\n"
    "in highp vec2 vUV;\n"
    "layout(yuv) out vec3 outYuv;\n"
    "\n"
    "highp float fastLanczos2(highp float x) {\n"
    "    highp float wA = x - 4.0;\n"
    "    highp float wB = x * wA - wA;\n"
    "    wA *= wA;\n"
    "    return wB * wA;\n"
    "}\n"
    "\n"
    "highp vec2 weightY(highp float dx, highp float dy, highp float c, highp vec3 data) {\n"
    "    highp float std = data.x;\n"
    "    highp vec2 dir = data.yz;\n"
    "    highp float edgeDis = (dx * dir.y) + (dy * dir.x);\n"
    "    highp float x = (((dx * dx) + (dy * dy)) + ((edgeDis * edgeDis) * ((clamp(((c * c) * std), 0.0, 1.0) * 0.7) - 1.0)));\n"
    "    highp float w = fastLanczos2(x);\n"
    "    return vec2(w, w * c);\n"
    "}\n"
    "\n"
    "highp vec2 edgeDirection(highp vec4 left, highp vec4 right) {\n"
    "    highp vec2 dir;\n"
    "    highp float RxLz = (right.x + (-left.z));\n"
    "    highp float RwLy = (right.w + (-left.y));\n"
    "    highp vec2 delta;\n"
    "    delta.x = (RxLz + RwLy);\n"
    "    delta.y = (RxLz + (-RwLy));\n"
    "    highp float lengthInv = inversesqrt((delta.x * delta.x + 3.075740e-05) + (delta.y * delta.y));\n"
    "    dir.x = (delta.x * lengthInv);\n"
    "    dir.y = (delta.y * lengthInv);\n"
    "    return dir;\n"
    "}\n"
    "\n"
    "// Computes pure SGSR v1 12-tap high-frequency edge detail deltaY without mutating base color.\n"
    "// Applied AFTER visual tone mapping so HDR/color curves NEVER soften SGSR sharpness.\n"
    "highp float computeSGSRDeltaY(highp vec2 uv, highp vec3 baseColor, highp float edgeSharpness, highp float edgeThreshold) {\n"
    "    highp vec2 srcSize = vec2(textureSize(uSrc, 0));\n"
    "    highp vec2 invSize = 1.0 / srcSize;\n"
    "\n"
    "    highp vec2 imgCoord = uv * srcSize + vec2(-0.5, 0.5);\n"
    "    highp vec2 imgCoordPixel = floor(imgCoord);\n"
    "    highp vec2 coord = imgCoordPixel * invSize;\n"
    "    highp vec2 pl = imgCoord - imgCoordPixel;\n"
    "\n"
    "    highp vec4 left  = textureGather(uSrc, coord, 1);\n"
    "    highp float edgeVote = abs(left.z - left.y) + abs(baseColor.g - left.y) + abs(baseColor.g - left.z);\n"
    "    if (edgeVote <= edgeThreshold) {\n"
    "        return 0.0;\n"
    "    }\n"
    "    coord.x += invSize.x;\n"
    "    highp vec4 right = textureGather(uSrc, coord + vec2(invSize.x, 0.0), 1);\n"
    "    highp vec4 upDown;\n"
    "    upDown.xy = textureGather(uSrc, coord + vec2(0.0, -invSize.y), 1).wz;\n"
    "    upDown.zw = textureGather(uSrc, coord + vec2(0.0,  invSize.y), 1).yx;\n"
    "\n"
    "    highp float mean = (left.y + left.z + right.x + right.w) * 0.25;\n"
    "    left   -= vec4(mean);\n"
    "    right  -= vec4(mean);\n"
    "    upDown -= vec4(mean);\n"
    "\n"
    "    highp float sum = (((((abs(left.x) + abs(left.y)) + abs(left.z)) + abs(left.w)) +\n"
    "                        (((abs(right.x) + abs(right.y)) + abs(right.z)) + abs(right.w))) +\n"
    "                        (((abs(upDown.x) + abs(upDown.y)) + abs(upDown.z)) + abs(upDown.w)));\n"
    "    highp float sumMean = 1.014185e+01 / max(sum, 1.0e-5);\n"
    "    highp float std = sumMean * sumMean;\n"
    "    highp vec3 data = vec3(std, edgeDirection(left, right));\n"
    "\n"
    "    highp vec2 aWY = vec2(0.0);\n"
    "    aWY += weightY(pl.x,       pl.y + 1.0, upDown.x, data);\n"
    "    aWY += weightY(pl.x - 1.0, pl.y + 1.0, upDown.y, data);\n"
    "    aWY += weightY(pl.x - 1.0, pl.y - 2.0, upDown.z, data);\n"
    "    aWY += weightY(pl.x,       pl.y - 2.0, upDown.w, data);\n"
    "    aWY += weightY(pl.x + 1.0, pl.y - 1.0, left.x,   data);\n"
    "    aWY += weightY(pl.x,       pl.y - 1.0, left.y,   data);\n"
    "    aWY += weightY(pl.x,       pl.y,       left.z,   data);\n"
    "    aWY += weightY(pl.x + 1.0, pl.y,       left.w,   data);\n"
    "    aWY += weightY(pl.x - 1.0, pl.y - 1.0, right.x,  data);\n"
    "    aWY += weightY(pl.x - 2.0, pl.y - 1.0, right.y,  data);\n"
    "    aWY += weightY(pl.x - 2.0, pl.y,       right.z,  data);\n"
    "    aWY += weightY(pl.x - 1.0, pl.y,       right.w,  data);\n"
    "\n"
    "    highp float finalY = aWY.y / max(abs(aWY.x), 1.0e-4) * sign(aWY.x);\n"
    "    highp float max4 = max(max(left.y, left.z), max(right.x, right.w));\n"
    "    highp float min4 = min(min(left.y, left.z), min(right.x, right.w));\n"
    "    finalY = clamp(edgeSharpness * finalY, min4, max4);\n"
    "    return clamp(finalY + mean - baseColor.g, -0.25, 0.25);\n"
    "}\n"
    "\n"
    "highp vec3 applyProVisual(highp vec3 srgb, highp vec2 uv) {\n"
    "    highp float vib     = uHdrA.x;\n"
    "    highp float shad    = uHdrA.y;\n"
    "    highp float cont    = uHdrA.z;\n"
    "    highp float temp    = uHdrA.w;\n"
    "    highp float hiso    = uHdrB.x;\n"
    "    highp float clar    = uHdrB.y;\n"
    "    highp float cinema  = uHdrB.z;\n"
    "    highp float hdrBst  = uHdrB.w;\n"
    "\n"
    "    highp vec3 lin = pow(max(srgb, vec3(0.0)), vec3(2.2));\n"
    "    highp float y = dot(lin, vec3(0.2126, 0.7152, 0.0722));\n"
    "\n"
    "    // 1. True-dark shadow detail lift (strictly confined to y < 0.22; zero washout on bright UI)\n"
    "    highp float yWork = y;\n"
    "    if (shad > 0.005 && y > 1.0e-5) {\n"
    "        highp float darkMask = (1.0 - smoothstep(0.01, 0.22, y)) * smoothstep(0.0001, 0.003, y);\n"
    "        highp float liftExp  = clamp(1.0 - shad * 0.45, 0.52, 1.0);\n"
    "        highp float yLifted  = pow(y, liftExp);\n"
    "        yWork = mix(y, yLifted, darkMask * 0.85);\n"
    "    }\n"
    "\n"
    "    // 2. Perceptual UI-protected S-curve contrast + restrained mid-highlight HDR depth\n"
    "    //    Light-gray UI cards (L ~0.78..0.95) & text (L ~0.55..0.68) keep full contrast, ZERO blowout!\n"
    "    highp float L = pow(clamp(yWork, 0.0, 1.0), 1.0 / 2.2);\n"
    "    highp float uiProtect = 1.0 - smoothstep(0.66, 0.86, L);\n"
    "    highp float darkKeep  = 1.0 - clamp(shad * 0.85, 0.0, 0.80) * (1.0 - smoothstep(0.05, 0.35, L));\n"
    "    highp float sDelta    = -sin(L * 6.2831853) * 0.075 * cont * uiProtect * darkKeep;\n"
    "\n"
    "    highp float bellMid   = smoothstep(0.18, 0.50, L) * (1.0 - smoothstep(0.58, 0.84, L));\n"
    "    highp float hdrDelta  = hdrBst * 0.038 * bellMid;\n"
    "\n"
    "    highp float L_out = clamp(L + sDelta + hdrDelta, 0.0, 1.0);\n"
    "\n"
    "    // 3. Smooth highlight shoulder (preserves bright gray-vs-white gradient; gentle glare cut in EyeCare)\n"
    "    if (hiso > 0.01 && L_out > 0.70) {\n"
    "        highp float t = (L_out - 0.70) / 0.30;\n"
    "        highp float compress = hiso * 0.22 * t * t;\n"
    "        L_out = max(0.70, L_out - compress * 0.30);\n"
    "    }\n"
    "    highp float yOut = pow(clamp(L_out, 0.0, 1.0), 2.2);\n"
    "\n"
    "    // 4. Hue-preserving luminance scaling with soft-knee gamut roll-off\n"
    "    highp float gain = (y > 1.0e-5) ? clamp(yOut / y, 0.35, 2.20) : 1.0;\n"
    "    highp vec3 outLin = lin * gain;\n"
    "    highp float peak = max(outLin.r, max(outLin.g, outLin.b));\n"
    "    if (peak > 1.0) {\n"
    "        highp float invPeak = 1.0 / peak;\n"
    "        highp float overshoot = clamp((peak - 1.0) / (peak + 0.5), 0.0, 0.45);\n"
    "        outLin = mix(outLin * invPeak, vec3(clamp(yOut, 0.0, 1.0)), overshoot * 0.45);\n"
    "    }\n"
    "\n"
    "    // 5. Restrained Cinema Teal-Orange & Color Temperature with bright-UI tint guard\n"
    "    highp float isEyeCare = (temp > 0.25 && hdrBst < 0.05) ? 1.0 : 0.0;\n"
    "    highp float uiTintGuard = mix(1.0 - smoothstep(0.78, 0.95, L_out), 1.0, isEyeCare);\n"
    "    if (cinema > 0.5) {\n"
    "        highp float wShad = (1.0 - smoothstep(0.05, 0.42, L_out)) * uiTintGuard;\n"
    "        highp float wHigh = smoothstep(0.32, 0.78, L_out) * uiTintGuard;\n"
    "        highp vec3 tealTint = vec3(0.90, 1.02, 1.11);\n"
    "        highp vec3 warmTint = vec3(1.10, 1.02, 0.88);\n"
    "        outLin *= mix(vec3(1.0), tealTint, wShad * 0.85);\n"
    "        outLin *= mix(vec3(1.0), warmTint, wHigh * 0.85);\n"
    "    }\n"
    "    if (abs(temp) > 0.01) {\n"
    "        highp float tEff = temp * uiTintGuard;\n"
    "        highp vec3 wb = (tEff >= 0.0)\n"
    "            ? vec3(1.0 + tEff * 0.16, 1.0 + tEff * 0.03, max(0.58, 1.0 - tEff * 0.36))\n"
    "            : vec3(max(0.76, 1.0 + tEff * 0.20), 1.0 - tEff * 0.02, 1.0 - tEff * 0.22);\n"
    "        outLin *= wb;\n"
    "    }\n"
    "\n"
    "    // 6. Back to sRGB + skin- & high-saturation-protected perceptual vibrance (no neon yellow!)\n"
    "    highp vec3 res = pow(clamp(outLin, 0.0, 1.0), vec3(1.0 / 2.2));\n"
    "    if (abs(vib) > 0.005) {\n"
    "        highp float maxC = max(res.r, max(res.g, res.b));\n"
    "        highp float minC = min(res.r, min(res.g, res.b));\n"
    "        highp float sat  = (maxC - minC) / max(maxC, 1.0e-4);\n"
    "        highp float skin = clamp((res.r - res.g) * 4.5, 0.0, 1.0)\n"
    "                         * clamp((res.g - res.b) * 4.5, 0.0, 1.0)\n"
    "                         * (1.0 - smoothstep(0.25, 0.48, res.r - res.g));\n"
    "        highp float satGuard = 1.0 - sat * sat * 0.82;\n"
    "        highp float vAmt = (vib >= 0.0)\n"
    "            ? (vib * 0.90 * satGuard * (1.0 - skin * 0.55))\n"
    "            : (vib * 0.85);\n"
    "        highp float lumaR = dot(res, vec3(0.2126, 0.7152, 0.0722));\n"
    "        res = clamp(mix(vec3(lumaR), res, 1.0 + vAmt), 0.0, 1.0);\n"
    "    }\n"
    "\n"
    "    // 7. 1.0px CAS-style halo-free micro-clarity (replaces blurry 6.5px wide kernel)\n"
    "    if (clar > 0.01) {\n"
    "        highp vec2 px = 1.0 / vec2(textureSize(uSrc, 0));\n"
    "        highp float c0 = dot(srgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "        highp float cL = dot(texture(uSrc, uv + vec2(-px.x, 0.0)).rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "        highp float cR = dot(texture(uSrc, uv + vec2( px.x, 0.0)).rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "        highp float cU = dot(texture(uSrc, uv + vec2(0.0, -px.y)).rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "        highp float cD = dot(texture(uSrc, uv + vec2(0.0,  px.y)).rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "        highp float avg4 = 0.25 * (cL + cR + cU + cD);\n"
    "        highp float mn = min(c0, min(min(cL, cR), min(cU, cD)));\n"
    "        highp float mx = max(c0, max(max(cL, cR), max(cU, cD)));\n"
    "        highp float casWeight = clamp(1.0 - (mx - mn) * 1.6, 0.15, 1.0);\n"
    "        highp float uiSharpGuard = 1.0 - smoothstep(0.75, 0.94, L_out);\n"
    "        highp float microDelta = clamp((c0 - avg4) * clar * 0.85 * casWeight * uiSharpGuard, -0.06, 0.06);\n"
    "        res = clamp(res + vec3(microDelta), 0.0, 1.0);\n"
    "    }\n"
    "\n"
    "    return res;\n"
    "}\n"
    "\n"
    "void main() {\n"
    "    int mode = int(uParams.x + 0.5);\n"
    "    int hdrAct = int(uParams.w + 0.5);\n"
    "    highp vec3 baseRgb = texture(uSrc, vUV).rgb;\n"
    "    highp float sgsrDeltaY = 0.0;\n"
    "    bool isSgsrLine = false;\n"
    "\n"
    "    if (mode == 3) {\n"
    "        if (abs(vUV.x - 0.5) < 0.0008) {\n"
    "            isSgsrLine = true;\n"
    "        } else if (vUV.x >= 0.5) {\n"
    "            sgsrDeltaY = computeSGSRDeltaY(vUV, baseRgb, 2.4, 4.0 / 255.0);\n"
    "        }\n"
    "    } else if (mode == 4) {\n"
    "        if (abs(vUV.x - 0.5) < 0.0008) {\n"
    "            isSgsrLine = true;\n"
    "        } else if (vUV.x < 0.5) {\n"
    "            sgsrDeltaY = computeSGSRDeltaY(vUV, baseRgb, 1.6, 8.0 / 255.0);\n"
    "        } else {\n"
    "            sgsrDeltaY = computeSGSRDeltaY(vUV, baseRgb, 2.4, 4.0 / 255.0);\n"
    "        }\n"
    "    } else if (mode != 0) {\n"
    "        sgsrDeltaY = computeSGSRDeltaY(vUV, baseRgb, uParams.y, uParams.z);\n"
    "    }\n"
    "\n"
    "    highp vec3 rgb;\n"
    "    if (isSgsrLine) {\n"
    "        rgb = vec3(0.0, 1.0, 0.2);\n"
    "    } else if (hdrAct == 2 && abs(vUV.x - 0.5) < 0.0009) {\n"
    "        rgb = vec3(0.98, 0.47, 0.18);\n"
    "    } else {\n"
    "        bool doVisual = (hdrAct == 1) || (hdrAct == 2 && vUV.x >= 0.5);\n"
    "        rgb = doVisual ? applyProVisual(baseRgb, vUV) : baseRgb;\n"
    "        if (abs(sgsrDeltaY) > 1.0e-5) {\n"
    "            highp float lumaOut = dot(rgb, vec3(0.2126, 0.7152, 0.0722));\n"
    "            highp float sgsrGuard = 1.0 - 0.30 * smoothstep(0.88, 1.0, lumaOut);\n"
    "            rgb = clamp(rgb + vec3(sgsrDeltaY * sgsrGuard), 0.0, 1.0);\n"
    "        }\n"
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
    ALOGI("SGSR v1 + Pro GameVisual/HDR v1.1.4 pipeline initialized (ctx=%p)", ctx);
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

    /* Calibrated v1.1.4 Pro GameVisual presets (high readability, zero UI blowout) */
    int vib = 0, shad = 0, cont = 0, temp = 0, hiso = 0, clar = 0, split = 0;
    float cinema = 0.0f, hdrBst = 0.0f;
    if (hdr == 1) { /* 自然 HDR */
        vib = 16; shad = 12; cont = 14; temp = 0; hiso = 16; clar = 18; hdrBst = 0.50f;
    } else if (hdr == 2) { /* 鲜艳通透 */
        vib = 28; shad = 10; cont = 18; temp = -4; hiso = 12; clar = 26; hdrBst = 0.62f;
    } else if (hdr == 3) { /* 暗区夜视 FPS */
        vib = 10; shad = 48; cont = 10; temp = 0; hiso = 18; clar = 28; hdrBst = 0.25f;
    } else if (hdr == 4) { /* 电影青橙 HDR */
        vib = 18; shad = 8; cont = 20; temp = -10; hiso = 18; clar = 16; cinema = 1.0f; hdrBst = 0.55f;
    } else if (hdr == 5) { /* 暖纸护眼 */
        vib = -8; shad = 6; cont = -6; temp = 24; hiso = 38; clar = 0; hdrBst = 0.0f;
    } else if (hdr == 6) { /* 自定义 */
        hdrBst = 0.45f;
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
        ALOGI("GameHDR v1.1.4 preset: %d -> %d (vib=%d shad=%d cont=%d temp=%d hiso=%d clar=%d split=%d)",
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

/* ==================== gppservice Teardown Deadlock Watchdog (v1.2.0) ====================
 * Guards two proven unbounded waits in /system_ext/lib64/libgppvppgfrcplussession.so
 * during high-load DestroySurfaceKHR -> Surface::disconnect -> GPPSession::disconnect():
 *   1. VppComponent::processFlush_l / processReconfig_l / processDrainDone_l unbounded cv::wait
 *      -> upgraded to 1200ms pthread_cond_timedwait (zero latency in normal path, safe escape on hang).
 *   2. VppComponent::flushsync() tight spin-loop waiting for OBD deque to drain while holding mutex
 *      -> adds 1ms lock-releasing yield after 32 spins (breaks livelock) + 800ms safe escape.
 * Controlled via `vendor.gpp.deadlock_guard` (default ON; set 0 to bypass). ZERO game injection.
 */

typedef void (*PFN_cv_wait)(void *cv, void *lk);
typedef void (*PFN_cv_notify_one)(void *cv);

static uintptr_t g_sess_base = 0;
static PFN_cv_wait g_orig_cv_wait = NULL;
static PFN_cv_notify_one g_orig_cv_notify_one = NULL;
static int g_watchdog_installed = 0;

static bool is_deadlock_guard_enabled(void) {
    char buf[96];
    buf[0] = '\0';
    if (__system_property_get("vendor.gpp.deadlock_guard", buf) > 0 && buf[0] == '0') {
        return false;
    }
    return true;
}

static int64_t me_now_mono_ms(void) {
    struct me_timespec ts = {0, 0};
    clock_gettime(1 /* CLOCK_MONOTONIC */, &ts);
    return ts.tv_sec * 1000LL + (ts.tv_nsec / 1000000LL);
}

static void hook_sess_cv_wait(void *cv, void *lk) {
    uintptr_t lr = (uintptr_t)__builtin_return_address(0);
    uintptr_t base = __atomic_load_n(&g_sess_base, __ATOMIC_ACQUIRE);
    uintptr_t off = (base != 0 && lr > base) ? (lr - base) : 0;

    int kind = 0;
    const char *tag = NULL;
    if (off >= 0x2f3c8u && off <= 0x2f3e0u) {
        kind = 1; tag = "processFlush_l";
    } else if (off >= 0x2f880u && off <= 0x2f898u) {
        kind = 2; tag = "processReconfig_l";
    } else if (off >= 0x341fcu && off <= 0x34214u) {
        kind = 3; tag = "processDrainDone_l";
    }

    if (kind != 0 && cv != NULL && lk != NULL && is_deadlock_guard_enabled()) {
        void *mtx = *(void **)lk;
        if (mtx != NULL) {
            struct me_timespec ts = {0, 0};
            clock_gettime(0 /* CLOCK_REALTIME */, &ts);
            ts.tv_nsec += 200000000LL;
            ts.tv_sec  += 1;
            if (ts.tv_nsec >= 1000000000LL) {
                ts.tv_sec += 1;
                ts.tv_nsec -= 1000000000LL;
            }
            int rc = pthread_cond_timedwait(cv, mtx, &ts);
            if (rc == 110 /* ETIMEDOUT */) {
                uint8_t *vpp = (uint8_t *)cv - 0x188;
                if (kind == 1) {
                    vpp[0xc9] = 1;
                    vpp[0xca] = 1;
                } else if (kind == 2) {
                    vpp[0xc8] = 1;
                } else if (kind == 3) {
                    vpp[0xcb] = 1;
                }
                ALOGW("VPP teardown deadlock broken in %s after 1200ms (off=0x%lx)", tag, (unsigned long)off);
            }
            return;
        }
    }

    if (g_orig_cv_wait) {
        g_orig_cv_wait(cv, lk);
    }
}

static __thread void *tls_spin_cv = NULL;
static __thread int tls_spin_cnt = 0;
static __thread int64_t tls_spin_start_ms = 0;

static void hook_sess_cv_notify_one(void *cv) {
    uintptr_t lr = (uintptr_t)__builtin_return_address(0);
    uintptr_t base = __atomic_load_n(&g_sess_base, __ATOMIC_ACQUIRE);
    uintptr_t off = (base != 0 && lr > base) ? (lr - base) : 0;

    if (g_orig_cv_notify_one) {
        g_orig_cv_notify_one(cv);
    }

    if (off >= 0x328f0u && off <= 0x32904u && cv != NULL && is_deadlock_guard_enabled()) {
        int64_t now = me_now_mono_ms();
        if (tls_spin_cv != cv || (now - tls_spin_start_ms) > 2000LL) {
            tls_spin_cv = cv;
            tls_spin_cnt = 1;
            tls_spin_start_ms = now;
            return;
        }
        tls_spin_cnt++;
        if (tls_spin_cnt > 32) {
            /* Release mutex(vpp+0x312c = cv-0x28) briefly so queueOBD thread can acquire & drain */
            void *mtx = (uint8_t *)cv - 0x28;
            pthread_mutex_unlock(mtx);
            usleep(1000);
            pthread_mutex_lock(mtx);
            if ((me_now_mono_ms() - tls_spin_start_ms) >= 800LL) {
                uint64_t *obd_sz = (uint64_t *)((uint8_t *)cv - 0x34);
                if (*obd_sz != 0) {
                    ALOGW("VPP flushsync OBD spin-deadlock broken after 800ms (remaining=%lu)",
                          (unsigned long)(*obd_sz));
                    *obd_sz = 0;
                }
                tls_spin_cnt = 0;
                tls_spin_cv = NULL;
            }
        }
    }
}

static uintptr_t me_fix_dyn_ptr(uintptr_t base, uint64_t val) {
    if (val == 0) return 0;
    return (val < base) ? (base + (uintptr_t)val) : (uintptr_t)val;
}

static bool me_patch_got(void **slot, void *rep, void **out_orig) {
    if (!slot) return false;
    void *cur = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (cur == rep) return false;
    uintptr_t page = (uintptr_t)slot & ~(uintptr_t)4095u;
    if (mprotect((void *)page, 4096u, 3 /* PROT_READ|PROT_WRITE */) != 0) return false;
    if (out_orig && *out_orig == NULL && cur != NULL) *out_orig = cur;
    __atomic_store_n(slot, rep, __ATOMIC_RELEASE);
    mprotect((void *)page, 4096u, 1 /* PROT_READ */);
    return true;
}

static void me_scan_rela(uintptr_t base, const struct me_elf64_rela *rela, size_t cnt,
                         const struct me_elf64_sym *symtab, const char *strtab, int *patched) {
    for (size_t i = 0; i < cnt; i++) {
        uint32_t rtype = (uint32_t)(rela[i].r_info & 0xffffffffu);
        if (rtype != 1025u && rtype != 1026u) continue;
        uint32_t sym_idx = (uint32_t)(rela[i].r_info >> 32);
        if (sym_idx == 0) continue;
        uint32_t noff = symtab[sym_idx].st_name;
        if (noff == 0) continue;
        const char *name = strtab + noff;
        void **slot = (void **)(base + (uintptr_t)rela[i].r_offset);
        if (strcmp(name, "_ZNSt3__118condition_variable4waitERNS_11unique_lockINS_5mutexEEE") == 0) {
            if (me_patch_got(slot, (void *)hook_sess_cv_wait, (void **)&g_orig_cv_wait)) (*patched)++;
        } else if (strcmp(name, "_ZNSt3__118condition_variable10notify_oneEv") == 0) {
            if (me_patch_got(slot, (void *)hook_sess_cv_notify_one, (void **)&g_orig_cv_notify_one)) (*patched)++;
        }
    }
}

static int me_watchdog_phdr_cb(struct me_dl_phdr_info *info, size_t sz, void *data) {
    (void)sz;
    int *patched = (int *)data;
    if (!info || !info->dlpi_name || strstr(info->dlpi_name, "libgppvppgfrcplussession.so") == NULL) {
        return 0;
    }
    uintptr_t base = (uintptr_t)info->dlpi_addr;
    __atomic_store_n(&g_sess_base, base, __ATOMIC_RELEASE);

    const struct me_elf64_dyn *dyn = NULL;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == 2u /* PT_DYNAMIC */) {
            dyn = (const struct me_elf64_dyn *)(base + (uintptr_t)info->dlpi_phdr[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;

    const struct me_elf64_sym *symtab = NULL;
    const char *strtab = NULL;
    const struct me_elf64_rela *jmprel = NULL, *rela = NULL;
    size_t pltrelsz = 0, relasz = 0, relaent = sizeof(struct me_elf64_rela);
    int pltrel = 7;
    for (const struct me_elf64_dyn *d = dyn; d->d_tag != 0; d++) {
        switch (d->d_tag) {
            case 6:  symtab = (const struct me_elf64_sym *)me_fix_dyn_ptr(base, d->d_val); break;
            case 5:  strtab = (const char *)me_fix_dyn_ptr(base, d->d_val); break;
            case 23: jmprel = (const struct me_elf64_rela *)me_fix_dyn_ptr(base, d->d_val); break;
            case 2:  pltrelsz = (size_t)d->d_val; break;
            case 20: pltrel = (int)d->d_val; break;
            case 7:  rela = (const struct me_elf64_rela *)me_fix_dyn_ptr(base, d->d_val); break;
            case 8:  relasz = (size_t)d->d_val; break;
            case 9:  relaent = (size_t)d->d_val; break;
            default: break;
        }
    }
    if (!symtab || !strtab || relaent != sizeof(struct me_elf64_rela)) return 0;
    if (jmprel && pltrelsz > 0 && pltrel == 7) {
        me_scan_rela(base, jmprel, pltrelsz / sizeof(struct me_elf64_rela), symtab, strtab, patched);
    }
    if (rela && relasz > 0) {
        me_scan_rela(base, rela, relasz / sizeof(struct me_elf64_rela), symtab, strtab, patched);
    }
    return 1;
}

static void install_gpp_teardown_watchdog(void) {
    if (__atomic_load_n(&g_watchdog_installed, __ATOMIC_ACQUIRE)) return;
    int patched = 0;
    dl_iterate_phdr(me_watchdog_phdr_cb, &patched);
    if (patched > 0) {
        __atomic_store_n(&g_watchdog_installed, 1, __ATOMIC_RELEASE);
        ALOGI("gpp_teardown_watchdog armed (base=0x%lx, got_hooks=%d)",
              (unsigned long)g_sess_base, patched);
    }
}

__attribute__((constructor))
static void me_on_load(void) {
    install_gpp_teardown_watchdog();
}

ME_EXPORT bool ME_Init(const void *config) {
    (void)config;
    install_gpp_teardown_watchdog();
    pthread_mutex_lock(&g_mutex);
    bool ok = ensure_gl_ready_locked();
    if (ok) {
        refresh_props_locked();
        ALOGI("ME_Init ok (sgsr=%d, hdr=%d, act=%d, wd=%d)",
              g_st.cachedMode, g_st.cachedHdr, g_st.hdrAct, g_watchdog_installed);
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
