// Speedometer untuk FR Legends
#include <dlfcn.h>
#include <jni.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

struct V3 { float x, y, z; };
static pthread_mutex_t kunci = PTHREAD_MUTEX_INITIALIZER;

#define API(ret, name, ...) static ret (*name)(__VA_ARGS__);
API(void*, il2cpp_domain_get)
API(void*, il2cpp_thread_attach, void*)
API(void**, il2cpp_domain_get_assemblies, void*, size_t*)
API(void*, il2cpp_assembly_get_image, void*)
API(void*, il2cpp_class_from_name, void*, const char*, const char*)
API(void*, il2cpp_class_get_method_from_name, void*, const char*, int)
API(void*, il2cpp_class_get_field_from_name, void*, const char*)
API(size_t, il2cpp_field_get_offset, void*)
API(void*, il2cpp_runtime_invoke, void*, void*, void**, void**)
API(void*, il2cpp_object_unbox, void*)

static void* mTransform;

static double now() {
    timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}

static void* call(void* method, void* obj) {
    void* err = nullptr;
    void* r = il2cpp_runtime_invoke(method, obj, nullptr, &err);
    return err ? nullptr : r;
}

static bool kait(void* kelas, void* baru, void (**lama)(void*, void*)) {
    if (!kelas) return false;
    void* up = il2cpp_class_get_method_from_name(kelas, "Update", 0);
    if (!up) return false;
    *lama = (void (*)(void*, void*))*(void**)up;
    *(void**)up = baru;
    return true;
}

static void* cariKelas(const char* ns, const char* nama) {
    size_t n = 0;
    void** a = il2cpp_domain_get_assemblies(il2cpp_domain_get(), &n);
    for (size_t i = 0; i < n; i++) {
        void* k = il2cpp_class_from_name(il2cpp_assembly_get_image(a[i]), ns, nama);
        if (k) return k;
    }
    return nullptr;
}

// ===== Speedometer: dibaca dari UIDial (speedometer bawaan game) =====
static void (*asliDial)(void*, void*);
static void *mText, *mGoTr, *mParent, *mChildOf, *mScale;
static size_t oCar, oGear, oKph, oNeedle, oTurbo, oBan, oEngine, oRpm, oRpmMax, oBoost, oPunya, oNeedle2;
static float dial[5];          // kmh, gigi, rpm 0..1, turbo, ban 0..1
static void* mFill;
static size_t oHp;
static double dialAktif = 0;

static void* isi(void* obj, size_t off) { return obj ? *(void**)((char*)obj + off) : nullptr; }

static void sembunyi(void* tr) {
    if (!tr) return;
    V3 nol = {0, 0, 0};
    void* arg[1] = {&nol};
    void* err = nullptr;
    il2cpp_runtime_invoke(mScale, tr, arg, &err);
}

static void* teks(void* komponen) {
    return komponen ? call(mText, komponen) : nullptr;
}

// String il2cpp: panjang setelah header objek, lalu karakter UTF-16
static int panjang(void* s) { return s ? *(int*)((char*)s + 2 * sizeof(void*)) : 0; }
static const uint16_t* huruf(void* s) { return (const uint16_t*)((char*)s + 2 * sizeof(void*) + 4); }

static void updateDial(void* self, void* method) {
    asliDial(self, method);
    void* engine = isi(isi(self, oCar), oEngine);
    void* kph = isi(self, oKph);
    void* gigi = isi(self, oGear);
    if (!engine || !kph || !gigi) return;

    float v = 0;
    void* s = teks(kph);
    for (int i = 0; i < panjang(s); i++)
        if (huruf(s)[i] >= '0' && huruf(s)[i] <= '9') v = v * 10 + (huruf(s)[i] - '0');
    void* g = teks(gigi);
    float kode = panjang(g) ? huruf(g)[0] : 'N';

    float rpm = *(float*)((char*)engine + oRpm);
    float maks = *(float*)((char*)engine + oRpmMax);

    pthread_mutex_lock(&kunci);
    dial[0] = v;
    dial[1] = kode;
    dial[2] = maks > 0 ? rpm / maks : 0;
    dial[3] = *(bool*)((char*)self + oPunya) ? fmaxf(0, *(float*)((char*)engine + oBoost)) : -1;  // -1 = tanpa turbo
    void* hp = isi(self, oHp);
    void* isiBan = hp ? call(mFill, hp) : nullptr;
    dial[4] = isiBan ? *(float*)il2cpp_object_unbox(isiBan) : -1;
    dialAktif = now();
    pthread_mutex_unlock(&kunci);

    // Sembunyikan speedometer dan meter ban bawaan
    void* jarum = isi(self, oNeedle);
    void* trJarum = jarum ? call(mGoTr, jarum) : nullptr;
    void* induk = trJarum ? call(mParent, trJarum) : nullptr;
    void* ban = isi(self, oBan);
    void* trBan = ban ? call(mTransform, ban) : nullptr;
    if (induk && trBan) {
        void* arg[1] = {induk};
        void* err = nullptr;
        void* r = il2cpp_runtime_invoke(mChildOf, trBan, arg, &err);
        if (!err && r && !*(bool*)il2cpp_object_unbox(r)) sembunyi(induk);
    }
    sembunyi(trJarum);
    void* jarum2 = isi(self, oNeedle2);
    if (jarum2) sembunyi(call(mGoTr, jarum2));
    sembunyi(call(mTransform, kph));
    sembunyi(call(mTransform, gigi));
    sembunyi(isi(self, oTurbo));
    sembunyi(trBan);
    if (hp) sembunyi(call(mTransform, hp));
}

static bool posisi(void* kelas, const char* nama, size_t* off) {
    void* f = kelas ? il2cpp_class_get_field_from_name(kelas, nama) : nullptr;
    if (f) *off = il2cpp_field_get_offset(f);
    return f != nullptr;
}

static void pasangDial(void* car, void* comp, void* trans) {
    void* ui = cariKelas("", "UIDial");
    void* mesin = cariKelas("", "EngineV2");
    void* go = cariKelas("UnityEngine", "GameObject");
    void* txt = cariKelas("UnityEngine.UI", "Text");
    if (!ui || !mesin || !go || !txt) return;
    mText = il2cpp_class_get_method_from_name(txt, "get_text", 0);
    mGoTr = il2cpp_class_get_method_from_name(go, "get_transform", 0);
    mParent = il2cpp_class_get_method_from_name(trans, "get_parent", 0);
    mChildOf = il2cpp_class_get_method_from_name(trans, "IsChildOf", 1);
    mScale = il2cpp_class_get_method_from_name(trans, "set_localScale", 1);
    void* gambar = cariKelas("UnityEngine.UI", "Image");
    if (!gambar) return;
    mFill = il2cpp_class_get_method_from_name(gambar, "get_fillAmount", 0);
    if (!mFill || !mText || !mGoTr || !mParent || !mChildOf || !mScale) return;
    if (posisi(ui, "car", &oCar) && posisi(ui, "gearNumberText", &oGear) &&
        posisi(ui, "kphText", &oKph) && posisi(ui, "rpmNeedle", &oNeedle) && posisi(ui, "rpmNeedle2", &oNeedle2) &&
        posisi(ui, "turboPane", &oTurbo) && posisi(ui, "tireBG", &oBan) && posisi(ui, "tireHp", &oHp) && posisi(ui, "hasTurbo", &oPunya) &&
        posisi(car, "<engine>k__BackingField", &oEngine) && posisi(mesin, "rpm", &oRpm) &&
        posisi(mesin, "<rpmMax>k__BackingField", &oRpmMax) &&
        posisi(mesin, "<turbo>k__BackingField", &oBoost))
        kait(ui, (void*)updateDial, &asliDial);
}

static void* mulai(void*) {
    void* lib;
    while (!(lib = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_NOW))) sleep(1);
#define AMBIL(name) *(void**)&name = dlsym(lib, #name); if (!name) { return nullptr; }
    AMBIL(il2cpp_domain_get) AMBIL(il2cpp_thread_attach)
    AMBIL(il2cpp_domain_get_assemblies) AMBIL(il2cpp_assembly_get_image)
    AMBIL(il2cpp_class_from_name) AMBIL(il2cpp_class_get_method_from_name)
    AMBIL(il2cpp_class_get_field_from_name) AMBIL(il2cpp_field_get_offset)
    AMBIL(il2cpp_runtime_invoke) AMBIL(il2cpp_object_unbox)
    sleep(8);  // tunggu il2cpp selesai inisialisasi
    il2cpp_thread_attach(il2cpp_domain_get());

    void* car = cariKelas("", "DriftCarV4");
    void* comp = cariKelas("UnityEngine", "Component");
    void* trans = cariKelas("UnityEngine", "Transform");
    if (!car || !comp || !trans) return nullptr;
    mTransform = il2cpp_class_get_method_from_name(comp, "get_transform", 0);
    if (mTransform) pasangDial(car, comp, trans);
    return nullptr;
}

// Isi: [tampil, kmh, gigi, rpm, turbo]
extern "C" JNIEXPORT void JNICALL
Java_speedo_Speedo_speedo(JNIEnv* env, jclass, jfloatArray keluar) {
    float d[6] = {0};
    pthread_mutex_lock(&kunci);
    if (now() - dialAktif < 0.3) {
        d[0] = 1;
        for (int i = 0; i < 5; i++) d[i + 1] = dial[i];
    }
    pthread_mutex_unlock(&kunci);
    env->SetFloatArrayRegion(keluar, 0, 6, d);
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM*, void*) {
    pthread_t t;
    pthread_create(&t, nullptr, mulai, nullptr);
    pthread_detach(t);
    return JNI_VERSION_1_6;
}
