#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2016 The CyanogenMod Project
# SPDX-FileCopyrightText: 2017-2025 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from extract_utils.file import File
from extract_utils.fixups_blob import (
    BlobFixupCtx,
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixups,
    lib_fixups_user_type,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)
from face.extract import extract_face_sdk

namespace_imports = [
    'device/xiaomi/rubyx',
    'hardware/mediatek',
    'hardware/mediatek/libmtkperf_client',
    'hardware/xiaomi',
]

def lib_fixup_vendor_suffix(lib: str, partition: str, *args, **kwargs):
    return f'{lib}-{partition}' if partition == 'vendor' else None


lib_fixups: lib_fixups_user_type = {
    **lib_fixups,
    ('vendor.mediatek.hardware.videotelephony@1.0',): lib_fixup_vendor_suffix,
}

blob_fixups: blob_fixups_user_type = {
    'system_ext/priv-app/ImsService/ImsService.apk': blob_fixup()
        .apktool_patch('blob-patches/ImsService.patch'),
    'system_ext/lib64/libimsma.so': blob_fixup()
        .replace_needed('libsink.so', 'libsink-mtk.so'),
    'system_ext/lib64/libsink-mtk.so': blob_fixup()
        .add_needed('libaudioclient_shim.so'),
    'system_ext/lib64/libsource.so': blob_fixup()
        .add_needed('libui_shim.so'),
    'vendor/bin/mi_thermald': blob_fixup()
        .binary_regex_replace(b'%d/on', b'%d/..'),
    ('vendor/bin/hw/android.hardware.gnss-service.mediatek',
    'vendor/lib64/hw/android.hardware.gnss-impl-mediatek.so'): blob_fixup()
        .replace_needed('android.hardware.gnss-V1-ndk_platform.so', "android.hardware.gnss-V1-ndk.so"),
    
    'vendor/bin/hw/android.hardware.media.c2@1.2-mediatek-64b': blob_fixup()
        .add_needed('libstagefright_foundation-v33.so')
        .replace_needed('libavservices_minijail_vendor.so', 'libavservices_minijail.so')
        # mov w0, #0x108 -> mov w0, #0x120
        .binary_regex_replace(b'\x00\x21\x80\x52', b'\x00\x24\x80\x52'),
    'vendor/etc/init/android.hardware.neuralnetworks@1.3-service-mtk-neuron.rc': blob_fixup()
        .regex_replace('start', 'enable'),
    'vendor/etc/init/init.cccimdinit.rc': blob_fixup()
        .regex_replace(r'\nservice ccci3_mdinit [^\n]*(\n[ \t]+[^\n]*)*\n', ''),
    ('vendor/firmware/txpowerctrl_gl.cfg',
     'vendor/firmware/txpowerctrl_gl_u.cfg',
     'vendor/firmware/txpowerctrl_in.cfg',
     'vendor/firmware/txpowerctrl_in_u.cfg'): blob_fixup()
        .regex_replace(r'\t', ''),
    
    'vendor/etc/vintf/manifest/manifest_media_c2_V1_2_default.xml': blob_fixup()
        .regex_replace('1.1', '1.2'),
    
    ('vendor/lib/libaalservice.so',
     'vendor/lib64/libaalservice.so'): blob_fixup()
        .replace_needed('libsensorndkbridge.so', 'android.hardware.sensors@1.0-convert-shared.so'),

    'vendor/bin/mnld': blob_fixup()
        .replace_needed('libsensorndkbridge.so', 'android.hardware.sensors@1.0-convert-shared.so')
        .replace_needed('libmnl.so', 'libmnl_mtk.so'),

    ('vendor/lib/hw/audio.primary.mt6877.so',
     'vendor/lib64/hw/audio.primary.mt6877.so'): blob_fixup()
        .add_needed('libstagefright_foundation-v33.so')
        .replace_needed('libalsautils.so', 'libalsautils-v31.so'),
    
    'vendor/lib64/libmnl_mtk.so': blob_fixup()
        .fix_soname()
        .add_needed('libcutils.so'),
    
    ('vendor/lib/libteei_daemon_vfs.so',
     'vendor/lib64/libteei_daemon_vfs.so',
     'vendor/lib64/libSQLiteModule_VER_ALL.so',
     'vendor/lib64/lib3a.flash.so',
     'vendor/lib64/lib3a.ae.stat.so',
     'vendor/lib64/lib3a.sensors.color.so',
     'vendor/lib64/lib3a.sensors.flicker.so',
     'vendor/lib64/libaaa_ltm.so'): blob_fixup()
        .add_needed('liblog.so'),
    
    'vendor/lib64/hw/vendor.mediatek.hardware.pq@2.14-impl.so': blob_fixup()
        .replace_needed('libutils.so', 'libutils-v32.so')
        .replace_needed('libsensorndkbridge.so', 'android.hardware.sensors@1.0-convert-shared.so'),
    
    ('vendor/lib64/libmtkcam_stdutils.so',
     'vendor/lib64/hw/android.hardware.camera.provider@2.6-impl-mediatek.so'): blob_fixup()
        .replace_needed('libutils.so', 'libutils-v32.so'),
    
    ('vendor/lib/libnvram.so',
     'vendor/lib64/libnvram.so',
     'vendor/lib64/libsysenv.so',
     'vendor/bin/hw/android.hardware.neuralnetworks@1.3-service-mtk-neuron'): blob_fixup()
        .add_needed('libbase_shim.so'),

    'vendor/bin/hw/mtkfusionrild': blob_fixup()
        .add_needed('libutils-v32.so'),
        
    ('vendor/lib/librt_extamp_intf.so',
     'vendor/lib/hw/audio.primary.mt6877.so',
     'vendor/lib64/hw/vendor.mediatek.hardware.pq@2.14-impl.so'): blob_fixup()
	    .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),

    ('system_ext/etc/init/init.vtservice.rc',
     'vendor/etc/init/android.hardware.neuralnetworks@1.3-service-mtk-neuron.rc'): blob_fixup()
        .regex_replace('start', 'enable'),
        
    ('vendor/lib/libvcodec_oal.so'): blob_fixup()
        .clear_symbol_version('__aeabi_memcpy')
        .clear_symbol_version('__aeabi_memset')
        .clear_symbol_version('__gnu_Unwind_Find_exidx'),
        
    ('vendor/lib64/libcam.hal3a.v3.so',
    'vendor/lib64/libeffecthal.base.so',
    'vendor/lib64/libmtkcam_grallocutils.so',
    'vendor/lib64/libmtkcam_3rdparty.vidhance.so'): blob_fixup()
        .replace_needed('libui.so', 'libui-v34.so'),

    ('vendor/lib64/libcodec2_mtk_vdec.so',
     'vendor/lib64/libcodec2_mtk_venc.so'): blob_fixup()
        .replace_needed('libformatter.so', 'libformatter_mtk.so'),

    'vendor/lib64/egl/libGLES_mali.so': blob_fixup()
        .binary_regex_replace(b'libladder.so\0', b'libauxfix.so\0')
        .binary_regex_replace(b'graphics.common-V5-ndk.so\0', b'graphics.common-V7-ndk.so\0'),
    ('vendor/bin/hw/android.hardware.graphics.allocator-V2-service-mediatek',
     'vendor/lib64/hw/android.hardware.graphics.allocator-V2-mediatek.so',
     'vendor/lib64/hw/mapper.mediatek.so',
     'vendor/lib64/libgpud.so'): blob_fixup()
        .binary_regex_replace(b'graphics.common-V5-ndk.so\0', b'graphics.common-V7-ndk.so\0'),

    # Camera OpenCL programs are precompiled for the r32p1 driver.
    'vendor/lib64/egl/libGLES_ml32.so': blob_fixup()
        .binary_regex_replace(b'libGLES_mali.so\0', b'libGLES_ml32.so\0')
        .binary_regex_replace(b'libgpud.so\0', b'libgp32.so\0'),
    'vendor/lib64/libgp32.so': blob_fixup()
        .binary_regex_replace(b'libgpud.so\0', b'libgp32.so\0'),
    'vendor/lib64/libOpenCL.so': blob_fixup()
        .binary_regex_replace(b'libGLES_mali.so\0', b'libGLES_ml32.so\0'),

    'vendor/lib64/libmialgoengine.so': blob_fixup()
        .replace_needed('libutils.so', 'libutils_mtk.so'),

    # Skip RefBase's CallStack dump and continue at the destructor cleanup.
    'vendor/lib64/libutils_mtk.so': blob_fixup()
        .sig_replace(
            '68 00 00 B0 08 01 45 F9 88 04 00 B5',
            '36 00 00 14',
        ),
}

module = ExtractUtilsModule(
    'rubyx',
    'xiaomi',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
    add_firmware_proprietary_file=True,
)
module.add_postprocess_fn(lambda _: extract_face_sdk(module.vendor_path))

if __name__ == '__main__':
    utils = ExtractUtils.device(module)
    utils.run()
