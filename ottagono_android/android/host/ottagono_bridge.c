// Clean-room, zero-Java Android 15/16/17 JNI transport, clipboard, storage & system-bar bridge for Ottagono.
// All GitHub API logic, JSON parsing, Markdown, Unified Diff, Base64, ETag caching, and UI run in pure Blood.
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "ottagono_bridge.h"

#include <android/log.h>
#include <fcntl.h>
#include <jni.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define OTT_TAG "OttagonoBridge"
#define OTT_HTTP_SLOTS 8u
#define OTT_MAX_BODY_BYTES (4u * 1024u * 1024u)
#define OTT_CHUNK_BYTES 16384u

typedef struct {
    uint32_t state; // 0=idle, 1=inflight, 2=done, 3=net_error
    uint32_t gen;
    uint32_t http_code;
    uint32_t rate_remaining;
    uint32_t rate_limit;
    char etag[192];
    uint8_t *body;
    size_t body_len;
} HttpSlot;

typedef struct {
    uint32_t slot;
    uint32_t gen;
    uint32_t method_id;
    char *url;
    char *token;
    char *etag;
    uint8_t *req_body;
    size_t req_body_len;
} HttpJob;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static ANativeActivity *g_activity = NULL;
static JavaVM *g_vm = NULL;
static jobject g_act_global = NULL;
static float g_scale = 3.0f;
static char g_data_dir[512] = "";
static HttpSlot g_slots[OTT_HTTP_SLOTS];

// --- JNI Helpers ---
static bool jni_clear(JNIEnv *env) {
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
        return true;
    }
    return false;
}

static JNIEnv *jni_attach(JavaVM *vm, bool *did_attach) {
    *did_attach = false;
    if (!vm) return NULL;
    void *raw = NULL;
    jint rc = (*vm)->GetEnv(vm, &raw, JNI_VERSION_1_6);
    if (rc == JNI_OK) return (JNIEnv *)raw;
    if (rc != JNI_EDETACHED) return NULL;
    JNIEnv *env = NULL;
    if ((*vm)->AttachCurrentThread(vm, &env, NULL) != JNI_OK || !env) return NULL;
    *did_attach = true;
    return env;
}

static void jni_detach(JavaVM *vm, bool did_attach) {
    if (did_attach && vm) (void)(*vm)->DetachCurrentThread(vm);
}

static void jstring_copy(JNIEnv *env, jstring js, char *out, size_t cap) {
    if (!out || cap == 0u) return;
    out[0] = '\0';
    if (!js) return;
    const char *utf = (*env)->GetStringUTFChars(env, js, NULL);
    if (!utf) {
        jni_clear(env);
        return;
    }
    size_t n = strlen(utf);
    if (n >= cap) n = cap - 1u;
    memcpy(out, utf, n);
    out[n] = '\0';
    (*env)->ReleaseStringUTFChars(env, js, utf);
}

static void apply_system_bar_appearance(JNIEnv *env, jobject act, bool light_bg) {
    if ((*env)->PushLocalFrame(env, 32) < 0) return;
    jclass act_cls = (*env)->GetObjectClass(env, act);
    if (!jni_clear(env) && act_cls) {
        jmethodID m_win = (*env)->GetMethodID(env, act_cls, "getWindow", "()Landroid/view/Window;");
        jobject win = (!jni_clear(env) && m_win) ? (*env)->CallObjectMethod(env, act, m_win) : NULL;
        jclass wcls = (!jni_clear(env) && win) ? (*env)->GetObjectClass(env, win) : NULL;
        jmethodID m_ctrl = (!jni_clear(env) && wcls) ? (*env)->GetMethodID(env, wcls, "getInsetsController", "()Landroid/view/WindowInsetsController;") : NULL;
        jobject ctrl = (!jni_clear(env) && m_ctrl) ? (*env)->CallObjectMethod(env, win, m_ctrl) : NULL;
        jclass ccls = (!jni_clear(env) && ctrl) ? (*env)->GetObjectClass(env, ctrl) : NULL;
        jmethodID m_app = (!jni_clear(env) && ccls) ? (*env)->GetMethodID(env, ccls, "setSystemBarsAppearance", "(II)V") : NULL;
        if (!jni_clear(env) && m_app) {
            jint flags = light_bg ? 24 : 0; // LIGHT_STATUS_BARS (8) | LIGHT_NAV_BARS (16)
            (*env)->CallVoidMethod(env, ctrl, m_app, flags, (jint)24);
            jni_clear(env);
        }
    }
    (*env)->PopLocalFrame(env, NULL);
}

static void configure_edge_to_edge(JNIEnv *env, jobject act) {
    if ((*env)->PushLocalFrame(env, 32) < 0) return;
    jclass act_cls = (*env)->GetObjectClass(env, act);
    if (!jni_clear(env) && act_cls) {
        jmethodID m_win = (*env)->GetMethodID(env, act_cls, "getWindow", "()Landroid/view/Window;");
        jobject win = (!jni_clear(env) && m_win) ? (*env)->CallObjectMethod(env, act, m_win) : NULL;
        jclass wcls = (!jni_clear(env) && win) ? (*env)->GetObjectClass(env, win) : NULL;
        if (!jni_clear(env) && wcls) {
            jmethodID m_sb = (*env)->GetMethodID(env, wcls, "setStatusBarColor", "(I)V");
            if (!jni_clear(env) && m_sb) { (*env)->CallVoidMethod(env, win, m_sb, (jint)0); jni_clear(env); }
            jmethodID m_nb = (*env)->GetMethodID(env, wcls, "setNavigationBarColor", "(I)V");
            if (!jni_clear(env) && m_nb) { (*env)->CallVoidMethod(env, win, m_nb, (jint)0); jni_clear(env); }
            jmethodID m_fit = (*env)->GetMethodID(env, wcls, "setDecorFitsSystemWindows", "(Z)V");
            if (!jni_clear(env) && m_fit) { (*env)->CallVoidMethod(env, win, m_fit, JNI_FALSE); jni_clear(env); }
        }
    }
    (*env)->PopLocalFrame(env, NULL);
    apply_system_bar_appearance(env, act, true);
}

// --- Lifecycle Hooks ---
void ottagono_bridge_set_activity(ANativeActivity *activity, float scale) {
    if (!activity) return;
    pthread_mutex_lock(&g_lock);
    g_activity = activity;
    g_vm = activity->vm;
    if (scale >= 0.5f && scale <= 8.0f) g_scale = scale;
    if (activity->internalDataPath && activity->internalDataPath[0] != '\0') {
        size_t n = strlen(activity->internalDataPath);
        if (n >= sizeof(g_data_dir)) n = sizeof(g_data_dir) - 1u;
        memcpy(g_data_dir, activity->internalDataPath, n);
        g_data_dir[n] = '\0';
    }
    bool attached = false;
    JNIEnv *env = jni_attach(g_vm, &attached);
    if (env && activity->clazz) {
        if (g_act_global) {
            (*env)->DeleteGlobalRef(env, g_act_global);
            g_act_global = NULL;
        }
        g_act_global = (*env)->NewGlobalRef(env, activity->clazz);
        jni_clear(env);
        configure_edge_to_edge(env, activity->clazz);
    }
    jni_detach(g_vm, attached);
    pthread_mutex_unlock(&g_lock);
}

void ottagono_bridge_update_scale(float scale) {
    if (scale < 0.5f || scale > 8.0f) return;
    pthread_mutex_lock(&g_lock);
    g_scale = scale;
    pthread_mutex_unlock(&g_lock);
}

void ottagono_bridge_clear_activity(ANativeActivity *activity) {
    pthread_mutex_lock(&g_lock);
    if (g_activity == activity) {
        bool attached = false;
        JNIEnv *env = jni_attach(g_vm, &attached);
        if (env && g_act_global) {
            (*env)->DeleteGlobalRef(env, g_act_global);
            g_act_global = NULL;
        }
        jni_detach(g_vm, attached);
        g_activity = NULL;
    }
    pthread_mutex_unlock(&g_lock);
}

// --- Insets, System Bars & Clock ---
void ottagono_host_get_insets(float *out_ltrb) {
    if (!out_ltrb) return;
    out_ltrb[0] = 0.0f;
    out_ltrb[1] = 42.0f;
    out_ltrb[2] = 0.0f;
    out_ltrb[3] = 26.0f;

    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    float scale = g_scale;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) return;

    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (!env) return;

    if ((*env)->PushLocalFrame(env, 32) == 0) {
        jclass act_cls = (*env)->GetObjectClass(env, act);
        jmethodID m_win = act_cls ? (*env)->GetMethodID(env, act_cls, "getWindow", "()Landroid/view/Window;") : NULL;
        jobject win = (!jni_clear(env) && m_win) ? (*env)->CallObjectMethod(env, act, m_win) : NULL;
        jclass wcls = (!jni_clear(env) && win) ? (*env)->GetObjectClass(env, win) : NULL;
        jmethodID m_dec = wcls ? (*env)->GetMethodID(env, wcls, "getDecorView", "()Landroid/view/View;") : NULL;
        jobject decor = (!jni_clear(env) && m_dec) ? (*env)->CallObjectMethod(env, win, m_dec) : NULL;
        jclass vcls = (!jni_clear(env) && decor) ? (*env)->GetObjectClass(env, decor) : NULL;
        jmethodID m_rwi = vcls ? (*env)->GetMethodID(env, vcls, "getRootWindowInsets", "()Landroid/view/WindowInsets;") : NULL;
        jobject wi = (!jni_clear(env) && m_rwi) ? (*env)->CallObjectMethod(env, decor, m_rwi) : NULL;

        if (!jni_clear(env) && wi) {
            jclass wicls = (*env)->GetObjectClass(env, wi);
            jmethodID m_get = wicls ? (*env)->GetMethodID(env, wicls, "getInsets", "(I)Landroid/graphics/Insets;") : NULL;
            jobject ins = (!jni_clear(env) && m_get) ? (*env)->CallObjectMethod(env, wi, m_get, (jint)135) : NULL;
            if (!jni_clear(env) && ins) {
                jclass icls = (*env)->GetObjectClass(env, ins);
                jfieldID fl = (*env)->GetFieldID(env, icls, "left", "I");
                jfieldID ft = (*env)->GetFieldID(env, icls, "top", "I");
                jfieldID fr = (*env)->GetFieldID(env, icls, "right", "I");
                jfieldID fb = (*env)->GetFieldID(env, icls, "bottom", "I");
                if (!jni_clear(env) && fl && ft && fr && fb) {
                    if (scale < 0.5f) scale = 1.0f;
                    out_ltrb[0] = (float)(*env)->GetIntField(env, ins, fl) / scale;
                    out_ltrb[1] = (float)(*env)->GetIntField(env, ins, ft) / scale;
                    out_ltrb[2] = (float)(*env)->GetIntField(env, ins, fr) / scale;
                    out_ltrb[3] = (float)(*env)->GetIntField(env, ins, fb) / scale;
                }
            }
        }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    jni_detach(vm, attached);
}

void ottagono_host_set_light_bars(uint32_t light) {
    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) return;
    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (env) {
        apply_system_bar_appearance(env, act, light != 0u);
        jni_detach(vm, attached);
    }
}

uint64_t ottagono_host_now_unix_sec(void) {
    time_t now = time(NULL);
    return now > 0 ? (uint64_t)now : 0uLL;
}

static uint32_t launch_view_intent(const char *action, const char *uri_str) {
    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) return 0u;

    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (!env) return 0u;

    uint32_t ok = 0u;
    if ((*env)->PushLocalFrame(env, 32) == 0) {
        jclass ucls = (*env)->FindClass(env, "android/net/Uri");
        jmethodID m_parse = (!jni_clear(env) && ucls) ? (*env)->GetStaticMethodID(env, ucls, "parse", "(Ljava/lang/String;)Landroid/net/Uri;") : NULL;
        jstring jurl = (!jni_clear(env) && m_parse) ? (*env)->NewStringUTF(env, uri_str) : NULL;
        jobject juri = (!jni_clear(env) && jurl) ? (*env)->CallStaticObjectMethod(env, ucls, m_parse, jurl) : NULL;

        jclass icls = (!jni_clear(env) && juri) ? (*env)->FindClass(env, "android/content/Intent") : NULL;
        jmethodID m_init = (!jni_clear(env) && icls) ? (*env)->GetMethodID(env, icls, "<init>", "(Ljava/lang/String;Landroid/net/Uri;)V") : NULL;
        jstring jact = (!jni_clear(env) && m_init) ? (*env)->NewStringUTF(env, action) : NULL;
        jobject intent = (!jni_clear(env) && jact) ? (*env)->NewObject(env, icls, m_init, jact, juri) : NULL;
        if (!jni_clear(env) && intent) {
            // If opening a github.com URL in browser from inside Ottagono, avoid looping back to ourselves by choosing browser package
            if (strcmp(action, "android.intent.action.VIEW") == 0 && strstr(uri_str, "github.com") != NULL) {
                jclass acls_p = (*env)->GetObjectClass(env, act);
                jmethodID m_pm = acls_p ? (*env)->GetMethodID(env, acls_p, "getPackageManager", "()Landroid/content/pm/PackageManager;") : NULL;
                jobject pm = (!jni_clear(env) && m_pm) ? (*env)->CallObjectMethod(env, act, m_pm) : NULL;
                jstring jprobe_s = (*env)->NewStringUTF(env, "https://example.com");
                jobject jprobe_uri = (!jni_clear(env) && jprobe_s) ? (*env)->CallStaticObjectMethod(env, ucls, m_parse, jprobe_s) : NULL;
                jobject probe_i = (!jni_clear(env) && jprobe_uri) ? (*env)->NewObject(env, icls, m_init, jact, jprobe_uri) : NULL;
                if (!jni_clear(env) && pm && probe_i) {
                    jclass pmcls = (*env)->GetObjectClass(env, pm);
                    jmethodID m_res = pmcls ? (*env)->GetMethodID(env, pmcls, "resolveActivity", "(Landroid/content/Intent;I)Landroid/content/pm/ResolveInfo;") : NULL;
                    jobject ri = (!jni_clear(env) && m_res) ? (*env)->CallObjectMethod(env, pm, m_res, probe_i, (jint)65536) : NULL;
                    if (!jni_clear(env) && ri) {
                        jclass ricls = (*env)->GetObjectClass(env, ri);
                        jfieldID f_ai = ricls ? (*env)->GetFieldID(env, ricls, "activityInfo", "Landroid/content/pm/ActivityInfo;") : NULL;
                        jobject ai = (!jni_clear(env) && f_ai) ? (*env)->GetObjectField(env, ri, f_ai) : NULL;
                        if (!jni_clear(env) && ai) {
                            jclass aicls = (*env)->GetObjectClass(env, ai);
                            jfieldID f_pn = aicls ? (*env)->GetFieldID(env, aicls, "packageName", "Ljava/lang/String;") : NULL;
                            jstring jbp = (!jni_clear(env) && f_pn) ? (jstring)(*env)->GetObjectField(env, ai, f_pn) : NULL;
                            if (!jni_clear(env) && jbp) {
                                char bpkg[128];
                                jstring_copy(env, jbp, bpkg, sizeof(bpkg));
                                if (bpkg[0] != '\0' && strcmp(bpkg, "android") != 0) {
                                    jmethodID m_sp = (*env)->GetMethodID(env, icls, "setPackage", "(Ljava/lang/String;)Landroid/content/Intent;");
                                    if (!jni_clear(env) && m_sp) { (void)(*env)->CallObjectMethod(env, intent, m_sp, jbp); jni_clear(env); }
                                }
                            }
                        }
                    }
                }
                jni_clear(env);
            }
            jmethodID m_flg = (*env)->GetMethodID(env, icls, "addFlags", "(I)Landroid/content/Intent;");
            if (!jni_clear(env) && m_flg) {
                (void)(*env)->CallObjectMethod(env, intent, m_flg, (jint)0x10000000);
                jni_clear(env);
            }
            jclass acls = (*env)->GetObjectClass(env, act);
            jmethodID m_start = (!jni_clear(env) && acls) ? (*env)->GetMethodID(env, acls, "startActivity", "(Landroid/content/Intent;)V") : NULL;
            if (!jni_clear(env) && m_start) {
                (*env)->CallVoidMethod(env, act, m_start, intent);
                if (!jni_clear(env)) ok = 1u;
            }
        }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    jni_detach(vm, attached);
    return ok;
}

uint32_t ottagono_host_open_url(const uint8_t *url, size_t url_len) {
    if (!url || url_len == 0u || url_len >= 1024u) return 0u;
    char ubuf[1024];
    memcpy(ubuf, url, url_len);
    ubuf[url_len] = '\0';
    return launch_view_intent("android.intent.action.VIEW", ubuf);
}

uint32_t ottagono_host_open_app_settings(void) {
    return launch_view_intent("android.settings.APP_OPEN_BY_DEFAULT_SETTINGS", "package:io.github.tedin7.ottagono");
}

// Reads and clears any pending github.com deep-link URI from Activity.getIntent().getDataString()
uint64_t ottagono_host_take_launch_url(uint8_t *out, size_t cap, uint64_t *need) {
    if (need) *need = 0uLL;
    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) return 0uLL;

    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (!env) return 0uLL;

    uint64_t copied = 0uLL;
    if ((*env)->PushLocalFrame(env, 32) == 0) {
        jclass acls = (*env)->GetObjectClass(env, act);
        jmethodID m_gi = acls ? (*env)->GetMethodID(env, acls, "getIntent", "()Landroid/content/Intent;") : NULL;
        jobject intent = (!jni_clear(env) && m_gi) ? (*env)->CallObjectMethod(env, act, m_gi) : NULL;
        if (!jni_clear(env) && intent) {
            jclass icls = (*env)->GetObjectClass(env, intent);
            jmethodID m_ds = icls ? (*env)->GetMethodID(env, icls, "getDataString", "()Ljava/lang/String;") : NULL;
            jstring jds = (!jni_clear(env) && m_ds) ? (jstring)(*env)->CallObjectMethod(env, intent, m_ds) : NULL;
            if (!jni_clear(env) && jds) {
                const char *utf = (*env)->GetStringUTFChars(env, jds, NULL);
                if (utf) {
                    size_t n = strlen(utf);
                    if (need) *need = (uint64_t)n;
                    if (out && cap >= n && n > 0u) {
                        memcpy(out, utf, n);
                        copied = (uint64_t)n;
                        // Clear Intent data so focus changes don't re-trigger the same deep link
                        jmethodID m_sd = (*env)->GetMethodID(env, icls, "setData", "(Landroid/net/Uri;)Landroid/content/Intent;");
                        if (!jni_clear(env) && m_sd) {
                            (void)(*env)->CallObjectMethod(env, intent, m_sd, NULL);
                            jni_clear(env);
                        }
                    }
                    (*env)->ReleaseStringUTFChars(env, jds, utf);
                }
            }
        }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    jni_detach(vm, attached);
    return copied;
}

// --- Clipboard (UI-thread JNI ClipboardManager) ---
uint64_t ottagono_host_clipboard_get(uint8_t *out, size_t cap, uint64_t *need) {
    if (need) *need = 0uLL;
    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) return 0uLL;

    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (!env) return 0uLL;

    uint64_t copied = 0uLL;
    if ((*env)->PushLocalFrame(env, 32) == 0) {
        jclass acls = (*env)->GetObjectClass(env, act);
        jmethodID m_svc = acls ? (*env)->GetMethodID(env, acls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;") : NULL;
        jstring jname = (!jni_clear(env) && m_svc) ? (*env)->NewStringUTF(env, "clipboard") : NULL;
        jobject cm = (!jni_clear(env) && jname) ? (*env)->CallObjectMethod(env, act, m_svc, jname) : NULL;
        if (!jni_clear(env) && cm) {
            jclass ccls = (*env)->GetObjectClass(env, cm);
            jmethodID m_clip = ccls ? (*env)->GetMethodID(env, ccls, "getPrimaryClip", "()Landroid/content/ClipData;") : NULL;
            jobject clip = (!jni_clear(env) && m_clip) ? (*env)->CallObjectMethod(env, cm, m_clip) : NULL;
            if (!jni_clear(env) && clip) {
                jclass dcls = (*env)->GetObjectClass(env, clip);
                jmethodID m_cnt = dcls ? (*env)->GetMethodID(env, dcls, "getItemCount", "()I") : NULL;
                jint cnt = (!jni_clear(env) && m_cnt) ? (*env)->CallIntMethod(env, clip, m_cnt) : 0;
                if (!jni_clear(env) && cnt > 0) {
                    jmethodID m_item = (*env)->GetMethodID(env, dcls, "getItemAt", "(I)Landroid/content/ClipData$Item;");
                    jobject item = (!jni_clear(env) && m_item) ? (*env)->CallObjectMethod(env, clip, m_item, (jint)0) : NULL;
                    if (!jni_clear(env) && item) {
                        jclass icls = (*env)->GetObjectClass(env, item);
                        jmethodID m_coerce = icls ? (*env)->GetMethodID(env, icls, "coerceToText", "(Landroid/content/Context;)Ljava/lang/CharSequence;") : NULL;
                        jobject cs = (!jni_clear(env) && m_coerce) ? (*env)->CallObjectMethod(env, item, m_coerce, act) : NULL;
                        if (!jni_clear(env) && cs) {
                            jclass cscls = (*env)->GetObjectClass(env, cs);
                            jmethodID m_ts = cscls ? (*env)->GetMethodID(env, cscls, "toString", "()Ljava/lang/String;") : NULL;
                            jstring js = (!jni_clear(env) && m_ts) ? (jstring)(*env)->CallObjectMethod(env, cs, m_ts) : NULL;
                            if (!jni_clear(env) && js) {
                                const char *utf = (*env)->GetStringUTFChars(env, js, NULL);
                                if (utf) {
                                    size_t n = strlen(utf);
                                    if (need) *need = (uint64_t)n;
                                    if (out && cap >= n && n > 0u) {
                                        memcpy(out, utf, n);
                                        copied = (uint64_t)n;
                                    }
                                    (*env)->ReleaseStringUTFChars(env, js, utf);
                                }
                            }
                        }
                    }
                }
            }
        }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    jni_detach(vm, attached);
    return copied;
}

uint32_t ottagono_host_clipboard_set(const uint8_t *text, size_t text_len) {
    if (!text || text_len == 0u || text_len >= 8192u) return 0u;
    char *tbuf = (char *)malloc(text_len + 1u);
    if (!tbuf) return 0u;
    memcpy(tbuf, text, text_len);
    tbuf[text_len] = '\0';

    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    jobject act = g_act_global;
    pthread_mutex_unlock(&g_lock);
    if (!vm || !act) { free(tbuf); return 0u; }

    bool attached = false;
    JNIEnv *env = jni_attach(vm, &attached);
    if (!env) { free(tbuf); return 0u; }

    uint32_t ok = 0u;
    if ((*env)->PushLocalFrame(env, 32) == 0) {
        jclass acls = (*env)->GetObjectClass(env, act);
        jmethodID m_svc = acls ? (*env)->GetMethodID(env, acls, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;") : NULL;
        jstring jname = (!jni_clear(env) && m_svc) ? (*env)->NewStringUTF(env, "clipboard") : NULL;
        jobject cm = (!jni_clear(env) && jname) ? (*env)->CallObjectMethod(env, act, m_svc, jname) : NULL;
        if (!jni_clear(env) && cm) {
            jclass cdcls = (*env)->FindClass(env, "android/content/ClipData");
            jmethodID m_new = (!jni_clear(env) && cdcls)
                ? (*env)->GetStaticMethodID(env, cdcls, "newPlainText", "(Ljava/lang/CharSequence;Ljava/lang/CharSequence;)Landroid/content/ClipData;")
                : NULL;
            jstring jlbl = (!jni_clear(env) && m_new) ? (*env)->NewStringUTF(env, "Ottagono") : NULL;
            jstring jtxt = (!jni_clear(env) && jlbl) ? (*env)->NewStringUTF(env, tbuf) : NULL;
            jobject clip = (!jni_clear(env) && jtxt) ? (*env)->CallStaticObjectMethod(env, cdcls, m_new, jlbl, jtxt) : NULL;
            if (!jni_clear(env) && clip) {
                jclass ccls = (*env)->GetObjectClass(env, cm);
                jmethodID m_set = ccls ? (*env)->GetMethodID(env, ccls, "setPrimaryClip", "(Landroid/content/ClipData;)V") : NULL;
                if (!jni_clear(env) && m_set) {
                    (*env)->CallVoidMethod(env, cm, m_set, clip);
                    if (!jni_clear(env)) ok = 1u;
                }
            }
        }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    jni_detach(vm, attached);
    free(tbuf);
    return ok;
}

// --- Atomic Sandboxed Storage (`0600` in internalDataPath) ---
static bool build_safe_storage_path(const uint8_t *key, size_t key_len, char *out_path, size_t cap) {
    if (!key || key_len == 0u || key_len > 120u || !out_path) return false;
    char safe[128];
    for (size_t i = 0; i < key_len; i++) {
        uint8_t c = key[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        if (!ok) return false;
        safe[i] = (char)c;
    }
    safe[key_len] = '\0';
    if (strstr(safe, "..") != NULL) return false;

    pthread_mutex_lock(&g_lock);
    char dir[512];
    strncpy(dir, g_data_dir, sizeof(dir) - 1u);
    dir[sizeof(dir) - 1u] = '\0';
    pthread_mutex_unlock(&g_lock);
    if (dir[0] == '\0') return false;

    int n = snprintf(out_path, cap, "%s/%s", dir, safe);
    return n > 0 && (size_t)n < cap;
}

uint64_t ottagono_host_storage_read(const uint8_t *key, size_t key_len, uint8_t *out, size_t cap, uint64_t *need) {
    if (need) *need = 0uLL;
    char path[680];
    if (!build_safe_storage_path(key, key_len, path, sizeof(path))) return 0uLL;

    struct stat st;
    if (stat(path, &st) != 0 || st.st_size <= 0 || (uint64_t)st.st_size > OTT_MAX_BODY_BYTES) return 0uLL;
    size_t sz = (size_t)st.st_size;
    if (need) *need = (uint64_t)sz;
    if (!out || cap < sz) return 0uLL;

    int fd = open(path, O_RDONLY);
    if (fd < 0) return 0uLL;
    size_t got = 0u;
    while (got < sz) {
        ssize_t r = read(fd, out + got, sz - got);
        if (r <= 0) break;
        got += (size_t)r;
    }
    close(fd);
    return (got == sz) ? (uint64_t)sz : 0uLL;
}

uint32_t ottagono_host_storage_write(const uint8_t *key, size_t key_len, const uint8_t *data, size_t data_len) {
    if (!data && data_len > 0u) return 0u;
    if (data_len > OTT_MAX_BODY_BYTES) return 0u;
    char path[680];
    char tmp[700];
    if (!build_safe_storage_path(key, key_len, path, sizeof(path))) return 0u;
    int nt = snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (nt <= 0 || (size_t)nt >= sizeof(tmp)) return 0u;

    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) return 0u;
    size_t written = 0u;
    while (written < data_len) {
        ssize_t w = write(fd, data + written, data_len - written);
        if (w <= 0) { close(fd); unlink(tmp); return 0u; }
        written += (size_t)w;
    }
    close(fd);
    if (rename(tmp, path) != 0) { unlink(tmp); return 0u; }
    return 1u;
}

uint32_t ottagono_host_storage_delete(const uint8_t *key, size_t key_len) {
    char path[680];
    if (!build_safe_storage_path(key, key_len, path, sizeof(path))) return 0u;
    return (unlink(path) == 0) ? 1u : 0u;
}

// --- 8-Slot Async HTTPS Engine (Audited Android BoringSSL via HttpURLConnection) ---
static char *dup_bytes_cstr(const uint8_t *p, size_t n) {
    if (!p || n == 0u) return NULL;
    char *s = (char *)malloc(n + 1u);
    if (!s) return NULL;
    memcpy(s, p, n);
    s[n] = '\0';
    return s;
}

static const char *method_name(uint32_t id) {
    switch (id) {
        case 1u: return "POST";
        case 2u: return "PATCH";
        case 3u: return "PUT";
        case 4u: return "DELETE";
        default: return "GET";
    }
}

static void *http_worker(void *arg) {
    HttpJob *job = (HttpJob *)arg;
    pthread_mutex_lock(&g_lock);
    JavaVM *vm = g_vm;
    pthread_mutex_unlock(&g_lock);

    uint32_t res_code = 0u;
    uint32_t rate_rem = 0xFFFFFFFFu;
    uint32_t rate_lim = 0u;
    char res_etag[192] = "";
    uint8_t *body = NULL;
    size_t body_len = 0u;
    size_t body_cap = 0u;
    bool ok = false;

    bool attached = false;
    JNIEnv *env = vm ? jni_attach(vm, &attached) : NULL;
    if (env && job->url && (*env)->PushLocalFrame(env, 64) == 0) {
        jobject conn = NULL;
        jobject is = NULL;
        jmethodID m_disc = NULL;
        jmethodID m_close = NULL;

        jclass ucls = (*env)->FindClass(env, "java/net/URL");
        jmethodID m_uinit = (!jni_clear(env) && ucls) ? (*env)->GetMethodID(env, ucls, "<init>", "(Ljava/lang/String;)V") : NULL;
        jmethodID m_open = (!jni_clear(env) && ucls) ? (*env)->GetMethodID(env, ucls, "openConnection", "()Ljava/net/URLConnection;") : NULL;
        jstring jurl = (!jni_clear(env) && m_uinit && m_open) ? (*env)->NewStringUTF(env, job->url) : NULL;
        jobject uobj = (!jni_clear(env) && jurl) ? (*env)->NewObject(env, ucls, m_uinit, jurl) : NULL;
        if (!jni_clear(env) && uobj) {
            conn = (*env)->CallObjectMethod(env, uobj, m_open);
            if (jni_clear(env)) conn = NULL;
        }

        if (conn) {
            jclass hcls = (*env)->FindClass(env, "java/net/HttpURLConnection");
            jmethodID m_method = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setRequestMethod", "(Ljava/lang/String;)V") : NULL;
            jmethodID m_ct = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setConnectTimeout", "(I)V") : NULL;
            jmethodID m_rt = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setReadTimeout", "(I)V") : NULL;
            jmethodID m_redir = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setInstanceFollowRedirects", "(Z)V") : NULL;
            jmethodID m_prop = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V") : NULL;
            jmethodID m_doout = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "setDoOutput", "(Z)V") : NULL;
            jmethodID m_os = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "getOutputStream", "()Ljava/io/OutputStream;") : NULL;
            jmethodID m_code = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "getResponseCode", "()I") : NULL;
            jmethodID m_hdr = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "getHeaderField", "(Ljava/lang/String;)Ljava/lang/String;") : NULL;
            jmethodID m_is = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "getInputStream", "()Ljava/io/InputStream;") : NULL;
            jmethodID m_es = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "getErrorStream", "()Ljava/io/InputStream;") : NULL;
            m_disc = (!jni_clear(env) && hcls) ? (*env)->GetMethodID(env, hcls, "disconnect", "()V") : NULL;

            if (!jni_clear(env) && m_method && m_ct && m_rt && m_prop && m_code) {
                // HttpURLConnection on Android supports GET/POST/PUT/DELETE/PATCH directly on API 29+
                const char *meth = method_name(job->method_id);
                jstring jmeth = (*env)->NewStringUTF(env, meth);
                if (!jni_clear(env) && jmeth) {
                    (*env)->CallVoidMethod(env, conn, m_method, jmeth);
                    if (jni_clear(env) && job->method_id == 2u) {
                        // Fallback if PATCH rejected: POST with X-HTTP-Method-Override
                        jstring jpost = (*env)->NewStringUTF(env, "POST");
                        (*env)->CallVoidMethod(env, conn, m_method, jpost);
                        jni_clear(env);
                        jstring ko = (*env)->NewStringUTF(env, "X-HTTP-Method-Override");
                        jstring vo = (*env)->NewStringUTF(env, "PATCH");
                        (*env)->CallVoidMethod(env, conn, m_prop, ko, vo);
                        jni_clear(env);
                    }
                }
                (*env)->CallVoidMethod(env, conn, m_ct, (jint)12000); jni_clear(env);
                (*env)->CallVoidMethod(env, conn, m_rt, (jint)20000); jni_clear(env);
                if (m_redir) { (*env)->CallVoidMethod(env, conn, m_redir, JNI_TRUE); jni_clear(env); }

                // Standard GitHub API headers
                bool is_oauth_web = (strstr(job->url, "github.com/login/") != NULL);
                const char *accept_v = is_oauth_web ? "application/json" : "application/vnd.github+json";
                jstring k_ua = (*env)->NewStringUTF(env, "User-Agent");
                jstring v_ua = (*env)->NewStringUTF(env, "Ottagono/0.1 (Pure-Blood; Android)");
                (*env)->CallVoidMethod(env, conn, m_prop, k_ua, v_ua); jni_clear(env);

                jstring k_ac = (*env)->NewStringUTF(env, "Accept");
                jstring v_ac = (*env)->NewStringUTF(env, accept_v);
                (*env)->CallVoidMethod(env, conn, m_prop, k_ac, v_ac); jni_clear(env);

                if (!is_oauth_web) {
                    jstring k_av = (*env)->NewStringUTF(env, "X-GitHub-Api-Version");
                    jstring v_av = (*env)->NewStringUTF(env, "2022-11-28");
                    (*env)->CallVoidMethod(env, conn, m_prop, k_av, v_av); jni_clear(env);
                }

                if (job->token && job->token[0] != '\0') {
                    size_t tl = strlen(job->token);
                    char *auth = (char *)malloc(tl + 16u);
                    if (auth) {
                        snprintf(auth, tl + 16u, "Bearer %s", job->token);
                        jstring k_au = (*env)->NewStringUTF(env, "Authorization");
                        jstring v_au = (*env)->NewStringUTF(env, auth);
                        (*env)->CallVoidMethod(env, conn, m_prop, k_au, v_au); jni_clear(env);
                        memset(auth, 0, tl + 16u);
                        free(auth);
                    }
                }

                if (job->method_id == 0u && job->etag && job->etag[0] != '\0') {
                    jstring k_et = (*env)->NewStringUTF(env, "If-None-Match");
                    jstring v_et = (*env)->NewStringUTF(env, job->etag);
                    (*env)->CallVoidMethod(env, conn, m_prop, k_et, v_et); jni_clear(env);
                }

                if (job->req_body && job->req_body_len > 0u && m_doout && m_os) {
                    jstring k_ct = (*env)->NewStringUTF(env, "Content-Type");
                    jstring v_ct = (*env)->NewStringUTF(env, "application/json; charset=utf-8");
                    (*env)->CallVoidMethod(env, conn, m_prop, k_ct, v_ct); jni_clear(env);
                    (*env)->CallVoidMethod(env, conn, m_doout, JNI_TRUE); jni_clear(env);
                    jobject os = (*env)->CallObjectMethod(env, conn, m_os);
                    if (!jni_clear(env) && os) {
                        jclass oscls = (*env)->GetObjectClass(env, os);
                        jmethodID m_wr = oscls ? (*env)->GetMethodID(env, oscls, "write", "([B)V") : NULL;
                        jmethodID m_osc = oscls ? (*env)->GetMethodID(env, oscls, "close", "()V") : NULL;
                        jbyteArray jreq = (*env)->NewByteArray(env, (jsize)job->req_body_len);
                        if (!jni_clear(env) && m_wr && jreq) {
                            (*env)->SetByteArrayRegion(env, jreq, 0, (jsize)job->req_body_len, (const jbyte *)job->req_body);
                            (*env)->CallVoidMethod(env, os, m_wr, jreq);
                            jni_clear(env);
                        }
                        if (m_osc) { (*env)->CallVoidMethod(env, os, m_osc); jni_clear(env); }
                    }
                }

                jint status = (*env)->CallIntMethod(env, conn, m_code);
                if (!jni_clear(env) && status > 0) {
                    res_code = (uint32_t)status;
                    ok = true;

                    if (m_hdr) {
                        jstring hk_et = (*env)->NewStringUTF(env, "ETag");
                        jstring hv_et = (jstring)(*env)->CallObjectMethod(env, conn, m_hdr, hk_et);
                        if (!jni_clear(env) && hv_et) jstring_copy(env, hv_et, res_etag, sizeof(res_etag));

                        char tmp_num[32];
                        jstring hk_rr = (*env)->NewStringUTF(env, "X-RateLimit-Remaining");
                        jstring hv_rr = (jstring)(*env)->CallObjectMethod(env, conn, m_hdr, hk_rr);
                        if (!jni_clear(env) && hv_rr) {
                            jstring_copy(env, hv_rr, tmp_num, sizeof(tmp_num));
                            if (tmp_num[0] >= '0' && tmp_num[0] <= '9') rate_rem = (uint32_t)strtoul(tmp_num, NULL, 10);
                        }
                        jstring hk_rl = (*env)->NewStringUTF(env, "X-RateLimit-Limit");
                        jstring hv_rl = (jstring)(*env)->CallObjectMethod(env, conn, m_hdr, hk_rl);
                        if (!jni_clear(env) && hv_rl) {
                            jstring_copy(env, hv_rl, tmp_num, sizeof(tmp_num));
                            if (tmp_num[0] >= '0' && tmp_num[0] <= '9') rate_lim = (uint32_t)strtoul(tmp_num, NULL, 10);
                        }
                    }

                    if (res_code != 204u && res_code != 304u) {
                        if (res_code >= 200u && res_code < 300u && m_is) {
                            is = (*env)->CallObjectMethod(env, conn, m_is);
                            if (jni_clear(env)) is = NULL;
                        } else if (m_es) {
                            is = (*env)->CallObjectMethod(env, conn, m_es);
                            if (jni_clear(env)) is = NULL;
                        }
                    }
                }
            }
        }

        if (is) {
            jclass is_cls = (*env)->GetObjectClass(env, is);
            jmethodID m_read = is_cls ? (*env)->GetMethodID(env, is_cls, "read", "([B)I") : NULL;
            m_close = is_cls ? (*env)->GetMethodID(env, is_cls, "close", "()V") : NULL;
            jbyteArray jbuf = (!jni_clear(env) && m_read) ? (*env)->NewByteArray(env, (jsize)OTT_CHUNK_BYTES) : NULL;
            if (!jni_clear(env) && m_read && jbuf) {
                for (;;) {
                    jint nr = (*env)->CallIntMethod(env, is, m_read, jbuf);
                    if (jni_clear(env) || nr < 0) break;
                    if (nr == 0) continue;
                    size_t add = (size_t)nr;
                    if (body_len + add > OTT_MAX_BODY_BYTES) break;
                    if (body_len + add + 1u > body_cap) {
                        size_t ncap = body_cap ? body_cap * 2u : 32768u;
                        while (ncap < body_len + add + 1u) ncap *= 2u;
                        if (ncap > OTT_MAX_BODY_BYTES + 1u) ncap = OTT_MAX_BODY_BYTES + 1u;
                        uint8_t *nb = (uint8_t *)realloc(body, ncap);
                        if (!nb) break;
                        body = nb;
                        body_cap = ncap;
                    }
                    (*env)->GetByteArrayRegion(env, jbuf, 0, nr, (jbyte *)(body + body_len));
                    if (jni_clear(env)) break;
                    body_len += add;
                }
            }
            if (m_close) { (*env)->CallVoidMethod(env, is, m_close); jni_clear(env); }
        }
        if (conn && m_disc) { (*env)->CallVoidMethod(env, conn, m_disc); jni_clear(env); }
        jni_clear(env);
        (*env)->PopLocalFrame(env, NULL);
    }
    if (vm) jni_detach(vm, attached);

    pthread_mutex_lock(&g_lock);
    HttpSlot *s = &g_slots[job->slot];
    if (s->gen == job->gen) {
        free(s->body);
        s->body = body;
        s->body_len = body_len;
        s->http_code = res_code;
        s->rate_remaining = rate_rem;
        s->rate_limit = rate_lim;
        strncpy(s->etag, res_etag, sizeof(s->etag) - 1u);
        s->etag[sizeof(s->etag) - 1u] = '\0';
        s->state = ok ? 2u : 3u;
        body = NULL;
    }
    pthread_mutex_unlock(&g_lock);

    free(body);
    if (job->token) { memset(job->token, 0, strlen(job->token)); free(job->token); }
    free(job->url);
    free(job->etag);
    free(job->req_body);
    free(job);
    return NULL;
}

uint32_t ottagono_host_http_start(
    uint32_t slot,
    uint32_t method_id,
    const uint8_t *url, size_t url_len,
    const uint8_t *token, size_t token_len,
    const uint8_t *etag, size_t etag_len,
    const uint8_t *body, size_t body_len
) {
    if (slot >= OTT_HTTP_SLOTS || !url || url_len == 0u || url_len >= 2048u) return 0u;

    HttpJob *job = (HttpJob *)calloc(1u, sizeof(HttpJob));
    if (!job) return 0u;
    job->slot = slot;
    job->method_id = method_id;
    job->url = dup_bytes_cstr(url, url_len);
    job->token = dup_bytes_cstr(token, token_len);
    job->etag = dup_bytes_cstr(etag, etag_len);
    if (body && body_len > 0u && body_len <= 1048576u) {
        job->req_body = (uint8_t *)malloc(body_len);
        if (job->req_body) {
            memcpy(job->req_body, body, body_len);
            job->req_body_len = body_len;
        }
    }
    if (!job->url) {
        free(job->token); free(job->etag); free(job->req_body); free(job);
        return 0u;
    }

    pthread_mutex_lock(&g_lock);
    HttpSlot *s = &g_slots[slot];
    s->gen += 1u;
    job->gen = s->gen;
    s->state = 1u;
    s->http_code = 0u;
    s->etag[0] = '\0';
    free(s->body);
    s->body = NULL;
    s->body_len = 0u;
    pthread_mutex_unlock(&g_lock);

    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    int rc = pthread_create(&th, &attr, http_worker, job);
    pthread_attr_destroy(&attr);
    if (rc != 0) {
        pthread_mutex_lock(&g_lock);
        if (s->gen == job->gen) s->state = 3u;
        pthread_mutex_unlock(&g_lock);
        if (job->token) { memset(job->token, 0, strlen(job->token)); free(job->token); }
        free(job->url); free(job->etag); free(job->req_body); free(job);
        return 0u;
    }
    return 1u;
}

uint32_t ottagono_host_http_status(uint32_t slot) {
    if (slot >= OTT_HTTP_SLOTS) return 0u;
    pthread_mutex_lock(&g_lock);
    uint32_t st = g_slots[slot].state;
    pthread_mutex_unlock(&g_lock);
    return st;
}

void ottagono_host_http_meta(uint32_t slot, uint32_t *out_meta4) {
    if (!out_meta4) return;
    out_meta4[0] = 0u; out_meta4[1] = 0xFFFFFFFFu; out_meta4[2] = 0u; out_meta4[3] = 0u;
    if (slot >= OTT_HTTP_SLOTS) return;
    pthread_mutex_lock(&g_lock);
    out_meta4[0] = g_slots[slot].http_code;
    out_meta4[1] = g_slots[slot].rate_remaining;
    out_meta4[2] = g_slots[slot].rate_limit;
    out_meta4[3] = (uint32_t)g_slots[slot].body_len;
    pthread_mutex_unlock(&g_lock);
}

uint64_t ottagono_host_http_take_etag(uint32_t slot, uint8_t *out, size_t cap, uint64_t *need) {
    if (need) *need = 0uLL;
    if (slot >= OTT_HTTP_SLOTS) return 0uLL;
    pthread_mutex_lock(&g_lock);
    size_t n = strlen(g_slots[slot].etag);
    if (need) *need = (uint64_t)n;
    uint64_t copied = 0uLL;
    if (out && cap >= n && n > 0u) {
        memcpy(out, g_slots[slot].etag, n);
        copied = (uint64_t)n;
    }
    pthread_mutex_unlock(&g_lock);
    return copied;
}

uint64_t ottagono_host_http_take_body(uint32_t slot, uint8_t *out, size_t cap, uint64_t *need) {
    if (need) *need = 0uLL;
    if (slot >= OTT_HTTP_SLOTS) return 0uLL;
    pthread_mutex_lock(&g_lock);
    HttpSlot *s = &g_slots[slot];
    size_t n = s->body_len;
    if (need) *need = (uint64_t)n;
    uint64_t copied = 0uLL;
    if (out && cap >= n && s->body && n > 0u) {
        memcpy(out, s->body, n);
        copied = (uint64_t)n;
    }
    // Clear slot after final read (or when caller passes non-null out / 0-byte body)
    if ((out && cap >= n) || n == 0u) {
        free(s->body);
        s->body = NULL;
        s->body_len = 0u;
        s->state = 0u;
    }
    pthread_mutex_unlock(&g_lock);
    return copied;
}
