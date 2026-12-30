//
// SPDX-FileCopyrightText: The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
//

// IMapper 4.0 on top of the stable-C mapper 5, for vendor code that only knows HIDL.
#define LOG_TAG "mapper4on5"
#include "Descriptor.h"
#include <android/hardware/graphics/mapper/IMapper.h>
#include <dlfcn.h>
#include <gralloctypes/Gralloc4.h>
#include <log/log.h>
#include <unistd.h>
#include <vector>

namespace g4 = android::gralloc4;
using namespace android::hardware;
using namespace android::hardware::graphics::mapper::V4_0;
using aidl::android::hardware::graphics::common::StandardMetadataType;

static Error err(int e) {
    switch (e) {
        case AIMAPPER_ERROR_NONE: return Error::NONE;
        case AIMAPPER_ERROR_BAD_DESCRIPTOR: return Error::BAD_DESCRIPTOR;
        case AIMAPPER_ERROR_BAD_BUFFER: return Error::BAD_BUFFER;
        case AIMAPPER_ERROR_BAD_VALUE: return Error::BAD_VALUE;
        case AIMAPPER_ERROR_NO_RESOURCES: return Error::NO_RESOURCES;
        default: return Error::UNSUPPORTED;
    }
}

static AIMapperV5* load() {
    void* so = dlopen("/vendor/lib64/hw/mapper.mediatek.so", RTLD_NOW | RTLD_LOCAL);
    if (!so) {
        ALOGE("%s", dlerror());
        return nullptr;
    }
    auto fn = reinterpret_cast<AIMapper_Error (*)(AIMapper**)>(dlsym(so, "AIMapper_loadIMapper"));
    AIMapper* m = nullptr;
    if (!fn || fn(&m) != AIMAPPER_ERROR_NONE || !m) return nullptr;
    return &m->v5;
}

static buffer_handle_t H(void* p) { return static_cast<buffer_handle_t>(p); }

struct Mapper4 : IMapper {
    AIMapperV5* const m;
    explicit Mapper4(AIMapperV5* v) : m(v) {}

    static bool valid(const BufferDescriptorInfo& d) {
        return d.width && d.height && d.layerCount && static_cast<int32_t>(d.format);
    }

    Return<void> createDescriptor(const BufferDescriptorInfo& d, createDescriptor_cb cb) override {
        hidl_vec<uint8_t> v;
        if (!valid(d)) {
            cb(Error::BAD_VALUE, v);
            return Void();
        }
        WireDesc w = toWire(d);
        v.resize(sizeof(w));
        memcpy(v.data(), &w, sizeof(w));
        cb(Error::NONE, v);
        return Void();
    }

    Return<void> importBuffer(const hidl_handle& raw, importBuffer_cb cb) override {
        buffer_handle_t out = nullptr;
        int e = raw.getNativeHandle() ? m->importBuffer(raw.getNativeHandle(), &out)
                                      : AIMAPPER_ERROR_BAD_BUFFER;
        cb(err(e), const_cast<native_handle_t*>(out));
        return Void();
    }

    Return<Error> freeBuffer(void* b) override {
        return b ? err(m->freeBuffer(H(b))) : Error::BAD_BUFFER;
    }

    int fetch(void* b, const char* name, int64_t value, std::vector<uint8_t>* v) {
        if (!b) return -AIMAPPER_ERROR_BAD_BUFFER;
        AIMapper_MetadataType t = {name, value};
        v->resize(256);
        int n = m->getMetadata(H(b), t, v->data(), v->size());
        if (n > static_cast<int>(v->size())) {
            v->resize(n);
            n = m->getMetadata(H(b), t, v->data(), v->size());
        }
        v->resize(n > 0 ? n : 0);
        return n;
    }

    template <typename T>
    bool same(void* b, StandardMetadataType t, T want) {
        std::vector<uint8_t> v;
        T got;
        if (fetch(b, GRALLOC4_STANDARD_METADATA_TYPE, static_cast<int64_t>(t), &v) < 0 ||
            v.size() < sizeof(T))
            return false;
        memcpy(&got, v.data() + v.size() - sizeof(T), sizeof(T));
        return got == want;
    }

    Return<Error> validateBufferSize(void* b, const BufferDescriptorInfo& d,
                                     uint32_t stride) override {
        if (!b) return Error::BAD_BUFFER;
        bool ok = same<uint64_t>(b, StandardMetadataType::WIDTH, d.width) &&
                  same<uint64_t>(b, StandardMetadataType::HEIGHT, d.height) &&
                  same<uint64_t>(b, StandardMetadataType::LAYER_COUNT, d.layerCount) &&
                  same<uint32_t>(b, StandardMetadataType::STRIDE, stride);
        return ok ? Error::NONE : Error::BAD_VALUE;
    }

    Return<void> getTransportSize(void* b, getTransportSize_cb cb) override {
        uint32_t fds = 0, ints = 0;
        int e = b ? m->getTransportSize(H(b), &fds, &ints) : AIMAPPER_ERROR_BAD_BUFFER;
        cb(err(e), fds, ints);
        return Void();
    }

    Return<void> lock(void* b, uint64_t usage, const Rect& r, const hidl_handle& fence,
                      lock_cb cb) override {
        const native_handle_t* f = fence.getNativeHandle();
        if (!b) {
            cb(Error::BAD_BUFFER, nullptr);
            return Void();
        }
        if (f && (f->numFds > 1 || f->numInts)) {
            cb(Error::BAD_VALUE, nullptr);
            return Void();
        }
        int fd = f && f->numFds == 1 ? dup(f->data[0]) : -1;
        void* out = nullptr;
        int e = m->lock(H(b), usage, ARect{r.left, r.top, r.left + r.width, r.top + r.height}, fd,
                        &out);
        cb(err(e), e ? nullptr : out);
        return Void();
    }

    template <typename CB>
    static void withFence(int e, int fd, CB cb) {
        NATIVE_HANDLE_DECLARE_STORAGE(store, 1, 0);
        hidl_handle h;
        if (fd >= 0) {
            native_handle_t* n = native_handle_init(store, 1, 0);
            n->data[0] = fd;
            h = n;
        }
        cb(err(e), h);
        if (fd >= 0) close(fd);
    }

    Return<void> unlock(void* b, unlock_cb cb) override {
        int fd = -1;
        int e = b ? m->unlock(H(b), &fd) : AIMAPPER_ERROR_BAD_BUFFER;
        withFence(e, fd, cb);
        return Void();
    }

    Return<void> flushLockedBuffer(void* b, flushLockedBuffer_cb cb) override {
        withFence(b ? m->flushLockedBuffer(H(b)) : AIMAPPER_ERROR_BAD_BUFFER, -1, cb);
        return Void();
    }

    Return<Error> rereadLockedBuffer(void* b) override {
        return b ? err(m->rereadLockedBuffer(H(b))) : Error::BAD_BUFFER;
    }

    Return<void> isSupported(const BufferDescriptorInfo& d, isSupported_cb cb) override {
        if (!valid(d)) {
            cb(Error::BAD_VALUE, false);
            return Void();
        }
        bool ok = false;
        auto a = allocator();
        bool sent = a && a->isSupported(toAidl(toWire(d)), &ok).isOk();
        cb(sent ? Error::NONE : Error::NO_RESOURCES, ok);
        return Void();
    }

    Return<void> get(void* b, const MetadataType& t, get_cb cb) override {
        std::vector<uint8_t> v;
        int n = fetch(b, t.name.c_str(), t.value, &v);
        cb(n < 0 ? err(-n) : Error::NONE, hidl_vec<uint8_t>(v));
        return Void();
    }

    Return<Error> set(void* b, const MetadataType& t, const hidl_vec<uint8_t>& v) override {
        if (!b) return Error::BAD_BUFFER;
        return err(m->setMetadata(H(b), {t.name.c_str(), t.value}, v.data(), v.size()));
    }

    Return<void> getFromBufferDescriptorInfo(const BufferDescriptorInfo& d, const MetadataType& t,
                                             getFromBufferDescriptorInfo_cb cb) override {
        hidl_vec<uint8_t> v;
        int e = -1;
        if (!valid(d)) {
            cb(Error::BAD_VALUE, v);
            return Void();
        }
        if (g4::isStandardMetadataType(t)) switch (g4::getStandardMetadataTypeValue(t)) {
            case StandardMetadataType::NAME: e = g4::encodeName(d.name, &v); break;
            case StandardMetadataType::WIDTH: e = g4::encodeWidth(d.width, &v); break;
            case StandardMetadataType::HEIGHT: e = g4::encodeHeight(d.height, &v); break;
            case StandardMetadataType::LAYER_COUNT: e = g4::encodeLayerCount(d.layerCount, &v); break;
            case StandardMetadataType::PIXEL_FORMAT_REQUESTED:
                e = g4::encodePixelFormatRequested(d.format, &v);
                break;
            case StandardMetadataType::USAGE: e = g4::encodeUsage(d.usage, &v); break;
            default: break;
        }
        cb(e ? Error::UNSUPPORTED : Error::NONE, v);
        return Void();
    }

    Return<void> listSupportedMetadataTypes(listSupportedMetadataTypes_cb cb) override {
        const AIMapper_MetadataTypeDescription* l = nullptr;
        size_t n = 0;
        int e = m->listSupportedMetadataTypes(&l, &n);
        hidl_vec<MetadataTypeDescription> v(e ? 0 : n);
        for (size_t i = 0; i < v.size(); i++) {
            v[i].metadataType = {l[i].metadataType.name, l[i].metadataType.value};
            if (l[i].description) v[i].description = l[i].description;
            v[i].isGettable = l[i].isGettable;
            v[i].isSettable = l[i].isSettable;
        }
        cb(err(e), v);
        return Void();
    }

    using Dump = std::vector<std::vector<MetadataDump>>;
    static void begin(void* c) { static_cast<Dump*>(c)->emplace_back(); }
    static void item(void* c, AIMapper_MetadataType t, const void* p, size_t n) {
        MetadataDump d;
        d.metadataType = {t.name, t.value};
        d.metadata.resize(n);
        memcpy(d.metadata.data(), p, n);
        static_cast<Dump*>(c)->back().push_back(d);
    }

    Return<void> dumpBuffer(void* b, dumpBuffer_cb cb) override {
        Dump d(1);
        int e = b ? m->dumpBuffer(H(b), item, &d) : AIMAPPER_ERROR_BAD_BUFFER;
        cb(err(e), BufferDump{d[0]});
        return Void();
    }

    Return<void> dumpBuffers(dumpBuffers_cb cb) override {
        Dump d;
        int e = m->dumpAllBuffers(begin, item, &d);
        hidl_vec<BufferDump> v(d.size());
        for (size_t i = 0; i < d.size(); i++) v[i].metadataDump = d[i];
        cb(err(e), v);
        return Void();
    }

    Return<void> getReservedRegion(void* b, getReservedRegion_cb cb) override {
        void* p = nullptr;
        uint64_t n = 0;
        int e = b ? m->getReservedRegion(H(b), &p, &n) : AIMAPPER_ERROR_BAD_BUFFER;
        cb(err(e), p, n);
        return Void();
    }
};

extern "C" __attribute__((visibility("default"))) IMapper* HIDL_FETCH_IMapper(const char*) {
    static AIMapperV5* v5 = load();
    return v5 ? new Mapper4(v5) : nullptr;
}
