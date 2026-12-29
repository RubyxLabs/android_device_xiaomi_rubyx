/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

/* Missing from Ruby's libgpu_aux. Report failure so the caller falls back. */
int GpuAuxBlitAHardwareBuffer(const void* src __attribute__((unused)),
                              const void* dst __attribute__((unused))) {
    return 1;
}
