//
// SPDX-FileCopyrightText: The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
//

// IAllocator 4.0 that hands requests to the AIDL allocator.
#define LOG_TAG "allocator4on5"
#include "Descriptor.h"
#include <android/hardware/graphics/allocator/4.0/IAllocator.h>
#include <cutils/native_handle.h>
#include <log/log.h>
#include <vector>

using namespace android::hardware;
using android::hardware::graphics::mapper::V4_0::Error;
using aidl::android::hardware::graphics::allocator::AllocationResult;

struct Allocator4 : android::hardware::graphics::allocator::V4_0::IAllocator {
    Return<void> allocate(const hidl_vec<uint8_t>& d, uint32_t count, allocate_cb cb) override {
        hidl_vec<hidl_handle> out;
        WireDesc w;
        if (d.size() != sizeof(w) || (memcpy(&w, d.data(), sizeof(w)), w.magic != kDescMagic)) {
            cb(Error::BAD_DESCRIPTOR, 0, out);
            return Void();
        }
        AllocationResult r;
        auto a = allocator();
        if (!a) {
            cb(Error::NO_RESOURCES, 0, out);
            return Void();
        }
        auto st = a->allocate2(toAidl(w), count, &r);
        if (!st.isOk()) {
            ALOGE("allocate2 %ux%u format %#x usage %#llx: %s", w.width, w.height, w.format,
                  (unsigned long long)w.usage, st.getDescription().c_str());
            int e = st.getServiceSpecificError();
            cb(e == 2 ? Error::UNSUPPORTED : e == 0 ? Error::BAD_DESCRIPTOR : Error::NO_RESOURCES, 0,
               out);
            return Void();
        }
        std::vector<native_handle_t*> raw;
        out.resize(r.buffers.size());
        for (size_t i = 0; i < r.buffers.size(); i++) {
            auto& b = r.buffers[i];
            native_handle_t* h = native_handle_create(b.fds.size(), b.ints.size());
            if (!h) break;
            for (size_t k = 0; k < b.fds.size(); k++) h->data[k] = b.fds[k].get();
            memcpy(h->data + b.fds.size(), b.ints.data(), b.ints.size() * sizeof(int));
            raw.push_back(h);
            out[i] = h;
        }
        bool ok = raw.size() == r.buffers.size();
        cb(ok ? Error::NONE : Error::NO_RESOURCES, r.stride, ok ? out : hidl_vec<hidl_handle>());
        for (auto h : raw) native_handle_delete(h);
        return Void();
    }
};

extern "C" __attribute__((visibility("default")))
android::hardware::graphics::allocator::V4_0::IAllocator* HIDL_FETCH_IAllocator(const char*) {
    return new Allocator4;
}
