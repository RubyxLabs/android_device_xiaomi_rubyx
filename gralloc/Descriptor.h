//
// SPDX-FileCopyrightText: The LineageOS Project
// SPDX-License-Identifier: Apache-2.0
//

#pragma once
#include <android/hardware/graphics/mapper/4.0/IMapper.h>
#include <aidl/android/hardware/graphics/allocator/IAllocator.h>
#include <android/binder_manager.h>
#include <algorithm>
#include <cstring>
#include <memory>

using V4Info = android::hardware::graphics::mapper::V4_0::IMapper::BufferDescriptorInfo;
using AidlInfo = aidl::android::hardware::graphics::allocator::BufferDescriptorInfo;
using AidlAllocator = aidl::android::hardware::graphics::allocator::IAllocator;

constexpr uint32_t kDescMagic = 0x35343347;

struct WireDesc {
    uint32_t magic, width, height, layers;
    int32_t format;
    uint32_t pad;
    uint64_t usage, reserved;
    char name[128];
};

inline WireDesc toWire(const V4Info& d) {
    WireDesc w = {};
    w.magic = kDescMagic;
    w.width = d.width;
    w.height = d.height;
    w.layers = d.layerCount;
    w.format = static_cast<int32_t>(d.format);
    w.usage = d.usage;
    w.reserved = d.reservedSize;
    std::string n = d.name;
    memcpy(w.name, n.data(), std::min(n.size(), sizeof(w.name) - 1));
    return w;
}

inline AidlInfo toAidl(const WireDesc& w) {
    AidlInfo a;
    memcpy(a.name.data(), w.name, sizeof(w.name));
    a.width = w.width;
    a.height = w.height;
    a.layerCount = w.layers;
    a.format = static_cast<decltype(a.format)>(w.format);
    a.usage = static_cast<decltype(a.usage)>(w.usage);
    a.reservedSize = w.reserved;
    return a;
}

inline std::shared_ptr<AidlAllocator> allocator() {
    static std::shared_ptr<AidlAllocator> a = AidlAllocator::fromBinder(
            ndk::SpAIBinder(AServiceManager_waitForService("android.hardware.graphics.allocator.IAllocator/default")));
    return a;
}
