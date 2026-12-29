/*
 * TB710FU MagicOS 10 Native AMediaCodec (libmediandk.so) VPP Interceptor (v1.2.0)
 * Self-contained freestanding ARM64 Android34 C implementation (zero external NDK sysroot needed).
 *
 * - Loaded ONLY inside LSPosed-scoped video player processes (PiliPlus libmpv.so,
 *   Honor Video HnAVFoundation libalita*.so, VLC, Kodi, etc.). NEVER loaded into games!
 * - Zero-text-patch ELF GOT/PLT hooking (safe with CFI/PAC/BTI/W^X).
 * - Injects Qualcomm Codec2 VPP keys (AIS 2x + CVP FRC + DEMO50) + dynamic 1.5x/2.0x
 *   playback speed auto-bypass (FRC_MODE_OFF <-> FRC_MODE_SMOOTH_MOTION).
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ==================== Minimal Android Bionic / ELF / JNI ABI ==================== */

#define ANDROID_LOG_INFO 4
#define ANDROID_LOG_WARN 5
#define LOG_TAG "TB710VppBridge"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)

#define RTLD_NOW    0x0002
#define RTLD_NOLOAD 0x0004
#define PROT_READ   0x1
#define PROT_WRITE  0x2
#define CLOCK_MONOTONIC 1

#define PT_DYNAMIC 2
#define DT_NULL     0
#define DT_PLTRELSZ 2
#define DT_STRTAB   5
#define DT_SYMTAB   6
#define DT_RELA     7
#define DT_RELASZ   8
#define DT_RELAENT  9
#define DT_PLTREL   20
#define DT_JMPREL   23
#define R_AARCH64_GLOB_DAT  1025
#define R_AARCH64_JUMP_SLOT 1026

typedef struct {
    int64_t tv_sec;
    int64_t tv_nsec;
} bionic_timespec_t;

typedef struct { uint64_t __private[5]; } bionic_mutex_t;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64_Phdr;

typedef struct {
    int64_t  d_tag;
    uint64_t d_val;
} Elf64_Dyn;

typedef struct {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
} Elf64_Sym;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} Elf64_Rela;

struct dl_phdr_info {
    uint64_t dlpi_addr;
    const char *dlpi_name;
    const Elf64_Phdr *dlpi_phdr;
    uint16_t dlpi_phnum;
};

/* Standard JNI vtable offsets (JNI 1.6+, ARM64: GetStringUTFChars=169, ReleaseStringUTFChars=170) */
typedef void *jobject;
typedef jobject jclass;
typedef jobject jstring;
typedef int32_t jint;
typedef float   jfloat;
typedef uint8_t jboolean;

struct JNINativeInterface_min {
    void *reserved[169];
    const char *(*GetStringUTFChars)(const struct JNINativeInterface_min **env, jstring str, jboolean *isCopy);
    void (*ReleaseStringUTFChars)(const struct JNINativeInterface_min **env, jstring str, const char *utf);
};
typedef const struct JNINativeInterface_min *JNIEnv;

extern int __android_log_print(int prio, const char *tag, const char *fmt, ...);
extern void *dlopen(const char *filename, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int dl_iterate_phdr(int (*cb)(struct dl_phdr_info *, size_t, void *), void *data);
extern int mprotect(void *addr, size_t len, int prot);
extern int clock_gettime(int clk_id, bionic_timespec_t *tp);
extern int pthread_mutex_lock(void *m);
extern int pthread_mutex_unlock(void *m);
extern int pthread_create(unsigned long *thread, const void *attr, void *(*start_routine)(void *), void *arg);
extern int pthread_detach(unsigned long thread);
extern int usleep(unsigned int usec);
extern int snprintf(char *str, size_t size, const char *format, ...);
extern int strcmp(const char *a, const char *b);
extern int strncmp(const char *a, const char *b, size_t n);
extern char *strstr(const char *hay, const char *needle);
extern size_t strlen(const char *s);
extern void *memset(void *s, int c, size_t n);

static void append_str(char *dst, size_t cap, const char *src) {
    size_t len = strlen(dst);
    if (len + 1 >= cap) return;
    size_t i = 0;
    while (src[i] && len + i + 1 < cap) {
        dst[len + i] = src[i];
        i++;
    }
    dst[len + i] = '\0';
}

/* ==================== AMediaCodec / AMediaFormat Pointers ==================== */

typedef int32_t media_status_t;
typedef void AMediaCodec;
typedef void AMediaFormat;
typedef void ANativeWindow;
typedef void AMediaCrypto;

typedef media_status_t (*PFN_AMediaCodec_configure)(
        AMediaCodec *codec, const AMediaFormat *format,
        ANativeWindow *surface, AMediaCrypto *crypto, uint32_t flags);
typedef media_status_t (*PFN_AMediaCodec_queueInputBuffer)(
        AMediaCodec *codec, size_t idx, int64_t offset, size_t size,
        uint64_t timeUs, uint32_t flags);
typedef media_status_t (*PFN_AMediaCodec_flush)(AMediaCodec *codec);
typedef media_status_t (*PFN_AMediaCodec_delete)(AMediaCodec *codec);
typedef media_status_t (*PFN_AMediaCodec_setParameters)(
        AMediaCodec *codec, const AMediaFormat *params);
typedef media_status_t (*PFN_AMediaCodec_getName)(AMediaCodec *codec, char **out_name);
typedef void (*PFN_AMediaCodec_releaseName)(AMediaCodec *codec, char *name);

typedef AMediaFormat* (*PFN_AMediaFormat_new)(void);
typedef media_status_t (*PFN_AMediaFormat_delete)(AMediaFormat *fmt);
typedef bool (*PFN_AMediaFormat_getString)(AMediaFormat *fmt, const char *name, const char **out);
typedef bool (*PFN_AMediaFormat_getInt32)(AMediaFormat *fmt, const char *name, int32_t *out);
typedef bool (*PFN_AMediaFormat_getFloat)(AMediaFormat *fmt, const char *name, float *out);
typedef void (*PFN_AMediaFormat_setString)(AMediaFormat *fmt, const char *name, const char *value);
typedef void (*PFN_AMediaFormat_setInt32)(AMediaFormat *fmt, const char *name, int32_t value);

static PFN_AMediaCodec_configure        orig_configure = NULL;
static PFN_AMediaCodec_queueInputBuffer orig_queueInputBuffer = NULL;
static PFN_AMediaCodec_flush            orig_flush = NULL;
static PFN_AMediaCodec_delete           orig_delete = NULL;
static PFN_AMediaCodec_setParameters    fn_setParameters = NULL;
static PFN_AMediaCodec_getName          fn_getName = NULL;
static PFN_AMediaCodec_releaseName      fn_releaseName = NULL;

static PFN_AMediaFormat_new             fn_fmtNew = NULL;
static PFN_AMediaFormat_delete          fn_fmtDelete = NULL;
static PFN_AMediaFormat_getString       fn_fmtGetString = NULL;
static PFN_AMediaFormat_getInt32        fn_fmtGetInt32 = NULL;
static PFN_AMediaFormat_getFloat        fn_fmtGetFloat = NULL;
static PFN_AMediaFormat_setString       fn_fmtSetString = NULL;
static PFN_AMediaFormat_setInt32        fn_fmtSetInt32 = NULL;

typedef struct {
    char pkg[128];
    int ais_enable;
    int frc_enable;
    char frc_interp[8];
    char frc_level[12];
    int allow_60_frc;
    int demo_split;
    int speed_bypass;
    int temp_limit_c;
    float bat_temp_c;
} VppConfig;

static bionic_mutex_t g_cfg_lock = {{0, 0, 0, 0, 0}};
static VppConfig g_cfg = {
    "unknown", 1, 1, "2X", "HIGH", 0, 0, 1, 45, 25.0f
};

#define MAX_TRACKED_CODECS 16
typedef struct {
    AMediaCodec *codec;
    char spec[48];
    char interp[8];
    char level[12];
    int64_t start_wall_us;
    int64_t reset_wall_us;
    int64_t win_start_wall_us;
    int64_t win_start_pts_us;
    int64_t max_pts_us;
    int win_frames;
    int high_streak;
    int norm_streak;
    bool frc_paused;
} TrackedStream;

static bionic_mutex_t g_stream_lock = {{0, 0, 0, 0, 0}};
static TrackedStream g_streams[MAX_TRACKED_CODECS];

static int64_t now_mono_us(void) {
    bionic_timespec_t ts = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000000LL + (ts.tv_nsec / 1000LL);
}

static bool init_mediandk_syms(void) {
    if (orig_configure && fn_fmtSetString) return true;
    void *h = dlopen("libmediandk.so", RTLD_NOLOAD | RTLD_NOW);
    if (!h) h = dlopen("libmediandk.so", RTLD_NOW);
    if (!h) return false;

    if (!orig_configure)        orig_configure = (PFN_AMediaCodec_configure)dlsym(h, "AMediaCodec_configure");
    if (!orig_queueInputBuffer) orig_queueInputBuffer = (PFN_AMediaCodec_queueInputBuffer)dlsym(h, "AMediaCodec_queueInputBuffer");
    if (!orig_flush)            orig_flush = (PFN_AMediaCodec_flush)dlsym(h, "AMediaCodec_flush");
    if (!orig_delete)           orig_delete = (PFN_AMediaCodec_delete)dlsym(h, "AMediaCodec_delete");
    fn_setParameters = (PFN_AMediaCodec_setParameters)dlsym(h, "AMediaCodec_setParameters");
    fn_getName       = (PFN_AMediaCodec_getName)dlsym(h, "AMediaCodec_getName");
    fn_releaseName   = (PFN_AMediaCodec_releaseName)dlsym(h, "AMediaCodec_releaseName");

    fn_fmtNew       = (PFN_AMediaFormat_new)dlsym(h, "AMediaFormat_new");
    fn_fmtDelete    = (PFN_AMediaFormat_delete)dlsym(h, "AMediaFormat_delete");
    fn_fmtGetString = (PFN_AMediaFormat_getString)dlsym(h, "AMediaFormat_getString");
    fn_fmtGetInt32  = (PFN_AMediaFormat_getInt32)dlsym(h, "AMediaFormat_getInt32");
    fn_fmtGetFloat  = (PFN_AMediaFormat_getFloat)dlsym(h, "AMediaFormat_getFloat");
    fn_fmtSetString = (PFN_AMediaFormat_setString)dlsym(h, "AMediaFormat_setString");
    fn_fmtSetInt32  = (PFN_AMediaFormat_setInt32)dlsym(h, "AMediaFormat_setInt32");

    return (orig_configure != NULL && fn_fmtSetString != NULL && fn_fmtGetInt32 != NULL);
}

static void stream_register(AMediaCodec *codec, const char *spec, const char *interp, const char *level) {
    int64_t now = now_mono_us();
    pthread_mutex_lock(&g_stream_lock);
    int free_idx = -1;
    int oldest_idx = 0;
    int64_t oldest_t = INT64_MAX;
    for (int i = 0; i < MAX_TRACKED_CODECS; i++) {
        if (g_streams[i].codec == codec) { free_idx = i; break; }
        if (g_streams[i].codec == NULL && free_idx < 0) free_idx = i;
        if (g_streams[i].start_wall_us < oldest_t) {
            oldest_t = g_streams[i].start_wall_us;
            oldest_idx = i;
        }
    }
    int idx = (free_idx >= 0) ? free_idx : oldest_idx;
    memset(&g_streams[idx], 0, sizeof(TrackedStream));
    g_streams[idx].codec = codec;
    snprintf(g_streams[idx].spec, sizeof(g_streams[idx].spec), "%s", spec);
    snprintf(g_streams[idx].interp, sizeof(g_streams[idx].interp), "%s", interp);
    snprintf(g_streams[idx].level, sizeof(g_streams[idx].level), "%s", level);
    g_streams[idx].start_wall_us = now;
    g_streams[idx].reset_wall_us = now;
    pthread_mutex_unlock(&g_stream_lock);
}

static void stream_reset(AMediaCodec *codec) {
    int64_t now = now_mono_us();
    pthread_mutex_lock(&g_stream_lock);
    for (int i = 0; i < MAX_TRACKED_CODECS; i++) {
        if (g_streams[i].codec == codec) {
            g_streams[i].reset_wall_us = now;
            g_streams[i].win_start_wall_us = 0;
            g_streams[i].win_start_pts_us = 0;
            g_streams[i].max_pts_us = 0;
            g_streams[i].win_frames = 0;
            g_streams[i].high_streak = 0;
            g_streams[i].norm_streak = 0;
            break;
        }
    }
    pthread_mutex_unlock(&g_stream_lock);
}

static void stream_remove(AMediaCodec *codec) {
    pthread_mutex_lock(&g_stream_lock);
    for (int i = 0; i < MAX_TRACKED_CODECS; i++) {
        if (g_streams[i].codec == codec) {
            g_streams[i].codec = NULL;
            break;
        }
    }
    pthread_mutex_unlock(&g_stream_lock);
}

static void apply_dynamic_frc(AMediaCodec *codec, bool enable, const char *interp, const char *level) {
    if (!fn_setParameters || !fn_fmtNew || !fn_fmtDelete || !fn_fmtSetString) return;
    AMediaFormat *p = fn_fmtNew();
    if (!p) return;
    if (!enable) {
        fn_fmtSetString(p, "vendor.qti-ext-vpp-frc.mode", "FRC_MODE_OFF");
    } else {
        char buf_interp[32];
        char buf_level[32];
        snprintf(buf_interp, sizeof(buf_interp), "FRC_INTERP_%s", interp);
        snprintf(buf_level, sizeof(buf_level), "FRC_LEVEL_%s", level);
        fn_fmtSetString(p, "vendor.qti-ext-vpp-frc.mode", "FRC_MODE_SMOOTH_MOTION");
        fn_fmtSetString(p, "vendor.qti-ext-vpp-frc.interp", buf_interp);
        fn_fmtSetString(p, "vendor.qti-ext-vpp-frc.level", buf_level);
    }
    fn_setParameters(codec, p);
    fn_fmtDelete(p);
}

static media_status_t hook_AMediaCodec_configure(
        AMediaCodec *codec, const AMediaFormat *format,
        ANativeWindow *surface, AMediaCrypto *crypto, uint32_t flags) {
    if (!orig_configure) init_mediandk_syms();
    if (!orig_configure) return -10000;

    if (!codec || !format || !surface || crypto != NULL || (flags & 1u) != 0) {
        return orig_configure(codec, format, surface, crypto, flags);
    }

    AMediaFormat *mfmt = (AMediaFormat *)format;
    const char *mime = NULL;
    if (!fn_fmtGetString || !fn_fmtGetString(mfmt, "mime", &mime) || !mime || strncmp(mime, "video/", 6) != 0) {
        return orig_configure(codec, format, surface, crypto, flags);
    }

    char *codec_name = NULL;
    if (fn_getName && fn_getName(codec, &codec_name) == 0 && codec_name) {
        bool is_qti = (strncmp(codec_name, "c2.qti.", 7) == 0);
        bool blocked = (strstr(codec_name, ".low_latency") != NULL ||
                        strstr(codec_name, ".sw.") != NULL ||
                        strstr(codec_name, ".secure") != NULL ||
                        strstr(codec_name, "encoder") != NULL);
        if (!is_qti || blocked) {
            if (fn_releaseName) fn_releaseName(codec, codec_name);
            return orig_configure(codec, format, surface, crypto, flags);
        }
    } else {
        return orig_configure(codec, format, surface, crypto, flags);
    }

    VppConfig cfg;
    pthread_mutex_lock(&g_cfg_lock);
    cfg = g_cfg;
    pthread_mutex_unlock(&g_cfg_lock);

    if (!cfg.ais_enable && !cfg.frc_enable) {
        if (fn_releaseName) fn_releaseName(codec, codec_name);
        return orig_configure(codec, format, surface, crypto, flags);
    }

    int32_t w = 0, h = 0, low_lat = 0, qti_low_lat = 0, fps_i = 0;
    float fps = 0.0f;
    fn_fmtGetInt32(mfmt, "width", &w);
    fn_fmtGetInt32(mfmt, "height", &h);
    if (w <= 0 || h <= 0) {
        if (fn_releaseName) fn_releaseName(codec, codec_name);
        return orig_configure(codec, format, surface, crypto, flags);
    }
    if (fn_fmtGetFloat && fn_fmtGetFloat(mfmt, "frame-rate", &fps) && fps > 0.0f) {
        /* float fps */
    } else if (fn_fmtGetInt32(mfmt, "frame-rate", &fps_i) && fps_i > 0) {
        fps = (float)fps_i;
    }

    char spec[48];
    if (fps > 0.0f) {
        snprintf(spec, sizeof(spec), "%dx%d@%dfps", w, h, (int)(fps + 0.5f));
    } else {
        snprintf(spec, sizeof(spec), "%dx%d", w, h);
    }

    fn_fmtGetInt32(mfmt, "low-latency", &low_lat);
    fn_fmtGetInt32(mfmt, "vendor.qti-ext-dec-low-latency.enable", &qti_low_lat);
    if (low_lat == 1 || qti_low_lat == 1) {
        ALOGI("BYPASS-NDK|%s|%s|low-latency", cfg.pkg, spec);
        if (fn_releaseName) fn_releaseName(codec, codec_name);
        return orig_configure(codec, format, surface, crypto, flags);
    }

    if (cfg.temp_limit_c > 0 && cfg.bat_temp_c >= (float)cfg.temp_limit_c) {
        ALOGI("BYPASS-NDK|%s|%s|thermal(%.1fC>=%dC)", cfg.pkg, spec, cfg.bat_temp_c, cfg.temp_limit_c);
        if (fn_releaseName) fn_releaseName(codec, codec_name);
        return orig_configure(codec, format, surface, crypto, flags);
    }

    int32_t short_side = (w < h) ? w : h;
    int32_t long_side  = (w > h) ? w : h;
    bool do_ais = cfg.ais_enable && short_side >= 240 && short_side <= 720 && long_side <= 1280;
    bool do_frc = cfg.frc_enable && short_side >= 240 && short_side <= 1080 && long_side <= 1920
                  && (fps <= 0.0f || fps < 45.0f || (cfg.allow_60_frc && fps <= 62.0f));

    if (!do_ais && !do_frc) {
        ALOGI("BYPASS-NDK|%s|%s|spec-out-of-range", cfg.pkg, spec);
        if (fn_releaseName) fn_releaseName(codec, codec_name);
        return orig_configure(codec, format, surface, crypto, flags);
    }

    const char *eff_interp = cfg.frc_interp;
    if (do_frc && (long_side > 1280 || short_side > 720) && strcmp(eff_interp, "2X") != 0) {
        eff_interp = "2X";
    }

    fn_fmtSetString(mfmt, "vendor.qti-ext-vpp.mode", "HQV_MODE_MANUAL");
    char act[96];
    act[0] = '\0';
    if (do_ais) {
        fn_fmtSetString(mfmt, "vendor.qti-ext-vpp-ais.mode", "AIS_AUTO");
        append_str(act, sizeof(act), "AIS-2X");
    }
    if (do_frc) {
        char buf_interp[32];
        char buf_level[32];
        snprintf(buf_interp, sizeof(buf_interp), "FRC_INTERP_%s", eff_interp);
        snprintf(buf_level, sizeof(buf_level), "FRC_LEVEL_%s", cfg.frc_level);
        fn_fmtSetString(mfmt, "vendor.qti-ext-vpp-frc.mode", "FRC_MODE_SMOOTH_MOTION");
        fn_fmtSetString(mfmt, "vendor.qti-ext-vpp-frc.interp", buf_interp);
        fn_fmtSetString(mfmt, "vendor.qti-ext-vpp-frc.level", buf_level);
        if (act[0] != '\0') append_str(act, sizeof(act), "+");
        char tmp[40];
        snprintf(tmp, sizeof(tmp), "FRC-%s(%s)", eff_interp, cfg.frc_level);
        append_str(act, sizeof(act), tmp);
        stream_register(codec, spec, eff_interp, cfg.frc_level);
    }
    if (cfg.demo_split && fn_fmtSetInt32) {
        fn_fmtSetInt32(mfmt, "vendor.qti-ext-vpp-demo.process-percent", 50);
        fn_fmtSetString(mfmt, "vendor.qti-ext-vpp-demo.process-side", "PROCESS_RIGHT");
        append_str(act, sizeof(act), "+DEMO50");
    }

    ALOGI("HIT-NDK|%s|%s|%s|%s", cfg.pkg, spec, act, codec_name);
    if (fn_releaseName) fn_releaseName(codec, codec_name);
    return orig_configure(codec, format, surface, crypto, flags);
}

static media_status_t hook_AMediaCodec_queueInputBuffer(
        AMediaCodec *codec, size_t idx, int64_t offset, size_t size,
        uint64_t timeUs, uint32_t flags) {
    if (!orig_queueInputBuffer) init_mediandk_syms();
    if (!orig_queueInputBuffer) return -10000;

    int speed_en = 0;
    char pkg_copy[128];
    pkg_copy[0] = '\0';
    pthread_mutex_lock(&g_cfg_lock);
    speed_en = g_cfg.speed_bypass;
    if (speed_en) snprintf(pkg_copy, sizeof(pkg_copy), "%s", g_cfg.pkg);
    pthread_mutex_unlock(&g_cfg_lock);

    if (speed_en && codec && (flags & 6u) == 0 && timeUs > 0) {
        int64_t now = now_mono_us();
        int action = 0;
        char spec_copy[48] = {0}, interp_copy[8] = {0}, level_copy[12] = {0};
        float disp_speed = 1.0f, disp_fps = 0.0f;

        pthread_mutex_lock(&g_stream_lock);
        for (int i = 0; i < MAX_TRACKED_CODECS; i++) {
            TrackedStream *st = &g_streams[i];
            if (st->codec != codec) continue;
            if (now - st->start_wall_us < 1000000LL || now - st->reset_wall_us < 400000LL) {
                break;
            }
            int64_t pts = (int64_t)timeUs;
            if (st->win_start_wall_us == 0
                    || (pts + 1000000LL) < st->max_pts_us
                    || (pts - st->max_pts_us) > 2500000LL) {
                st->win_start_wall_us = now;
                st->win_start_pts_us = pts;
                st->max_pts_us = pts;
                st->win_frames = 1;
                break;
            }
            if (pts > st->max_pts_us) st->max_pts_us = pts;
            st->win_frames++;
            int64_t dwall = now - st->win_start_wall_us;
            if (st->win_frames >= 8 && dwall >= 300000LL) {
                int64_t dpts = st->max_pts_us - st->win_start_pts_us;
                if (dpts > 0) {
                    float speed = (float)dpts / (float)dwall;
                    float wfps = (float)st->win_frames * 1000000.0f / (float)dwall;
                    if (speed >= 1.25f && speed <= 6.0f) {
                        st->high_streak++;
                        st->norm_streak = 0;
                        if (!st->frc_paused && st->high_streak >= 2) {
                            st->frc_paused = true;
                            action = 1;
                            disp_speed = speed;
                            disp_fps = wfps;
                            snprintf(spec_copy, sizeof(spec_copy), "%s", st->spec);
                            snprintf(interp_copy, sizeof(interp_copy), "%s", st->interp);
                            snprintf(level_copy, sizeof(level_copy), "%s", st->level);
                        }
                    } else if (speed >= 0.65f && speed <= 1.15f) {
                        st->norm_streak++;
                        st->high_streak = 0;
                        if (st->frc_paused && st->norm_streak >= 2) {
                            st->frc_paused = false;
                            action = 2;
                            disp_speed = speed;
                            disp_fps = wfps;
                            snprintf(spec_copy, sizeof(spec_copy), "%s", st->spec);
                            snprintf(interp_copy, sizeof(interp_copy), "%s", st->interp);
                            snprintf(level_copy, sizeof(level_copy), "%s", st->level);
                        }
                    }
                }
                st->win_start_wall_us = now;
                st->win_start_pts_us = st->max_pts_us;
                st->win_frames = 0;
            }
            break;
        }
        pthread_mutex_unlock(&g_stream_lock);

        if (action == 1) {
            apply_dynamic_frc(codec, false, interp_copy, level_copy);
            ALOGI("SPEED-BYPASS-NDK|%s|%s|%.2fx(%.0ffps)->FRC-OFF", pkg_copy, spec_copy, disp_speed, disp_fps);
        } else if (action == 2) {
            apply_dynamic_frc(codec, true, interp_copy, level_copy);
            ALOGI("SPEED-RESUME-NDK|%s|%s|%.2fx(%.0ffps)->FRC-ON", pkg_copy, spec_copy, disp_speed, disp_fps);
        }
    }

    return orig_queueInputBuffer(codec, idx, offset, size, timeUs, flags);
}

static media_status_t hook_AMediaCodec_flush(AMediaCodec *codec) {
    if (!orig_flush) init_mediandk_syms();
    if (codec) stream_reset(codec);
    return orig_flush ? orig_flush(codec) : -10000;
}

static media_status_t hook_AMediaCodec_delete(AMediaCodec *codec) {
    if (!orig_delete) init_mediandk_syms();
    if (codec) stream_remove(codec);
    return orig_delete ? orig_delete(codec) : -10000;
}

/* ==================== ELF GOT/PLT Hooking Engine ==================== */

static bool should_patch_so(const char *name) {
    if (!name || name[0] == '\0') return false;
    if (strstr(name, "libtb710_vpp_ndk") != NULL) return false;
    if (strstr(name, "libmediandk.so") != NULL) return false;
    if (strstr(name, "/apex/") != NULL) return false;
    if (strstr(name, "/vendor/") != NULL) return false;
    if (strstr(name, "/system/lib64/") != NULL) return false;
    if (strstr(name, "/system_ext/lib64/") != NULL) return false;
    if (strstr(name, "libmpv") != NULL) return true;
    if (strstr(name, "libalita") != NULL) return true;
    if (strstr(name, "HnAVFoundation") != NULL) return true;
    if (strstr(name, "libavcodec") != NULL) return true;
    if (strstr(name, "libijk") != NULL) return true;
    if (strstr(name, "libvlc") != NULL) return true;
    if (strstr(name, "libkodi") != NULL) return true;
    if (strstr(name, "/data/app/") != NULL && strstr(name, "libflutter") == NULL && strstr(name, "libapp.so") == NULL) {
        return true;
    }
    return false;
}

static bool patch_got_slot(void **slot, void *replacement, void **out_orig) {
    if (!slot) return false;
    void *cur = __atomic_load_n(slot, __ATOMIC_ACQUIRE);
    if (cur == replacement) return false;

    const uintptr_t pg = 4096u;
    uintptr_t page_start = (uintptr_t)slot & ~(pg - 1u);
    if (mprotect((void *)page_start, (size_t)pg, PROT_READ | PROT_WRITE) != 0) {
        return false;
    }
    if (out_orig && *out_orig == NULL && cur != NULL) {
        *out_orig = cur;
    }
    __atomic_store_n(slot, replacement, __ATOMIC_RELEASE);
    mprotect((void *)page_start, (size_t)pg, PROT_READ);
    return true;
}

typedef struct {
    int patched_count;
} ScanCtx;

static void scan_rela_table(uintptr_t base, const Elf64_Rela *rela, size_t count,
                            const Elf64_Sym *symtab, const char *strtab,
                            const char *so_name, ScanCtx *ctx) {
    if (!rela || !symtab || !strtab || count == 0) return;
    for (size_t i = 0; i < count; i++) {
        uint32_t rtype = (uint32_t)(rela[i].r_info & 0xffffffffu);
        if (rtype != R_AARCH64_JUMP_SLOT && rtype != R_AARCH64_GLOB_DAT) continue;
        uint32_t sym_idx = (uint32_t)(rela[i].r_info >> 32);
        if (sym_idx == 0) continue;
        uint32_t name_off = symtab[sym_idx].st_name;
        if (name_off == 0) continue;
        const char *sym_name = strtab + name_off;

        void *target = NULL;
        void **orig_ptr = NULL;
        if (strcmp(sym_name, "AMediaCodec_configure") == 0) {
            target = (void *)hook_AMediaCodec_configure;
            orig_ptr = (void **)&orig_configure;
        } else if (strcmp(sym_name, "AMediaCodec_queueInputBuffer") == 0) {
            target = (void *)hook_AMediaCodec_queueInputBuffer;
            orig_ptr = (void **)&orig_queueInputBuffer;
        } else if (strcmp(sym_name, "AMediaCodec_flush") == 0) {
            target = (void *)hook_AMediaCodec_flush;
            orig_ptr = (void **)&orig_flush;
        } else if (strcmp(sym_name, "AMediaCodec_delete") == 0) {
            target = (void *)hook_AMediaCodec_delete;
            orig_ptr = (void **)&orig_delete;
        } else {
            continue;
        }

        void **slot = (void **)(base + rela[i].r_offset);
        if (patch_got_slot(slot, target, orig_ptr)) {
            ctx->patched_count++;
            ALOGI("NDK-GOT-HOOK|%s|%s", so_name, sym_name);
        }
    }
}

static uintptr_t fix_dyn_ptr(uintptr_t base, uint64_t val) {
    if (val == 0) return 0;
    return (val < base) ? (base + (uintptr_t)val) : (uintptr_t)val;
}

static int phdr_cb(struct dl_phdr_info *info, size_t size, void *data) {
    (void)size;
    ScanCtx *ctx = (ScanCtx *)data;
    if (!info || !should_patch_so(info->dlpi_name)) return 0;

    uintptr_t base = (uintptr_t)info->dlpi_addr;
    const Elf64_Dyn *dyn = NULL;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
            dyn = (const Elf64_Dyn *)(base + (uintptr_t)info->dlpi_phdr[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;

    const Elf64_Sym *symtab = NULL;
    const char *strtab = NULL;
    const Elf64_Rela *jmprel = NULL;
    size_t pltrelsz = 0;
    const Elf64_Rela *rela = NULL;
    size_t relasz = 0;
    size_t relaent = sizeof(Elf64_Rela);
    int pltrel_type = DT_RELA;

    for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; d++) {
        switch (d->d_tag) {
            case DT_SYMTAB:   symtab = (const Elf64_Sym *)fix_dyn_ptr(base, d->d_val); break;
            case DT_STRTAB:   strtab = (const char *)fix_dyn_ptr(base, d->d_val); break;
            case DT_JMPREL:   jmprel = (const Elf64_Rela *)fix_dyn_ptr(base, d->d_val); break;
            case DT_PLTRELSZ: pltrelsz = (size_t)d->d_val; break;
            case DT_PLTREL:   pltrel_type = (int)d->d_val; break;
            case DT_RELA:     rela = (const Elf64_Rela *)fix_dyn_ptr(base, d->d_val); break;
            case DT_RELASZ:   relasz = (size_t)d->d_val; break;
            case DT_RELAENT:  relaent = (size_t)d->d_val; break;
            default: break;
        }
    }

    if (!symtab || !strtab || relaent != sizeof(Elf64_Rela)) return 0;
    if (jmprel && pltrelsz > 0 && pltrel_type == DT_RELA) {
        scan_rela_table(base, jmprel, pltrelsz / sizeof(Elf64_Rela), symtab, strtab, info->dlpi_name, ctx);
    }
    if (rela && relasz > 0) {
        scan_rela_table(base, rela, relasz / sizeof(Elf64_Rela), symtab, strtab, info->dlpi_name, ctx);
    }
    return 0;
}

/* ==================== JNI Exports ==================== */

__attribute__((visibility("default")))
void Java_com_tb710_gppbridge_VideoVppHook_nativeUpdateConfig(
        JNIEnv *env, jclass clazz,
        jstring jpkg, jint ais_en, jint frc_en,
        jstring jinterp, jstring jlevel,
        jint allow60, jint demo_split, jint speed_bypass,
        jint temp_limit_c, jfloat bat_temp_c) {
    (void)clazz;
    pthread_mutex_lock(&g_cfg_lock);
    if (jpkg && env && *env && (*env)->GetStringUTFChars) {
        const char *s = (*env)->GetStringUTFChars(env, jpkg, NULL);
        if (s) {
            snprintf(g_cfg.pkg, sizeof(g_cfg.pkg), "%s", s);
            (*env)->ReleaseStringUTFChars(env, jpkg, s);
        }
    }
    if (jinterp && env && *env && (*env)->GetStringUTFChars) {
        const char *s = (*env)->GetStringUTFChars(env, jinterp, NULL);
        if (s) {
            snprintf(g_cfg.frc_interp, sizeof(g_cfg.frc_interp), "%s", s);
            (*env)->ReleaseStringUTFChars(env, jinterp, s);
        }
    }
    if (jlevel && env && *env && (*env)->GetStringUTFChars) {
        const char *s = (*env)->GetStringUTFChars(env, jlevel, NULL);
        if (s) {
            snprintf(g_cfg.frc_level, sizeof(g_cfg.frc_level), "%s", s);
            (*env)->ReleaseStringUTFChars(env, jlevel, s);
        }
    }
    g_cfg.ais_enable   = ais_en;
    g_cfg.frc_enable   = frc_en;
    g_cfg.allow_60_frc = allow60;
    g_cfg.demo_split   = demo_split;
    g_cfg.speed_bypass = speed_bypass;
    g_cfg.temp_limit_c = temp_limit_c;
    g_cfg.bat_temp_c   = bat_temp_c;
    pthread_mutex_unlock(&g_cfg_lock);
}

static bionic_mutex_t g_scan_lock = {{0, 0, 0, 0, 0}};
static volatile int g_total_patched = 0;
static volatile int g_watcher_started = 0;

static int scan_and_hook_once(void) {
    pthread_mutex_lock(&g_scan_lock);
    init_mediandk_syms();
    ScanCtx ctx = { 0 };
    dl_iterate_phdr(phdr_cb, &ctx);
    if (ctx.patched_count > 0) {
        g_total_patched += ctx.patched_count;
    }
    pthread_mutex_unlock(&g_scan_lock);
    return ctx.patched_count;
}

static void *got_watcher_thread(void *arg) {
    (void)arg;
    int ticks = 0;
    int post_hit_ticks = 0;
    while (ticks < 180) {
        usleep(g_total_patched > 0 ? 2000000u : (ticks < 40 ? 200000u : 1000000u));
        int n = scan_and_hook_once();
        if (n > 0) {
            ALOGI("NDK-WATCHER|patched=%d total=%d", n, g_total_patched);
            post_hit_ticks = 0;
        } else if (g_total_patched > 0) {
            post_hit_ticks++;
            if (post_hit_ticks >= 5) break;
        }
        ticks++;
    }
    return NULL;
}

__attribute__((visibility("default")))
jint Java_com_tb710_gppbridge_VideoVppHook_nativeScanAndHook(JNIEnv *env, jclass clazz) {
    (void)env;
    (void)clazz;
    int n = scan_and_hook_once();
    if (__sync_bool_compare_and_swap(&g_watcher_started, 0, 1)) {
        unsigned long tid = 0;
        if (pthread_create(&tid, NULL, got_watcher_thread, NULL) == 0) {
            pthread_detach(tid);
        }
    }
    return n;
}
