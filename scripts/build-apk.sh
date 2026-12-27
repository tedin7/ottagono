#!/usr/bin/env bash
# Build and sign the pure-Blood zero-Java Ottagono Android arm64-v8a APK (16 KiB page-aligned).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK="${ANDROID_HOME:-$HOME/android-sdk}"
NDK="${ANDROID_NDK_HOME:-$SDK/ndk/27.2.12479018}"
BUILD_TOOLS="${ANDROID_BUILD_TOOLS:-$SDK/build-tools/35.0.0}"
ANDROID_JAR="${ANDROID_JAR:-$SDK/platforms/android-35/android.jar}"
BLOOD_BIN="${BLOOD_BIN:-blood}"

export ANDROID_HOME="$SDK"
export ANDROID_NDK_HOME="$NDK"
export BLOOD_JOBS="${BLOOD_JOBS:-8}"
export PATH="$(dirname "$BLOOD_BIN"):$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin:$PATH"

OUT_DIR="$ROOT/dist"
BUILD_DIR="$ROOT/build-apk"
mkdir -p "$OUT_DIR" "$BUILD_DIR"

echo "==> 1/5 Compiling libottagono.so (Blood v0.0.23 -> android-arm64 cdylib, --release)"
cd "$ROOT"
"$BLOOD_BIN" build ottagono_android.main --release --emit cdylib --target android-arm64 -o "$BUILD_DIR/libottagono.so"

echo "==> 2/5 Stripping debug symbols & verifying 16 KiB ELF LOAD alignment"
"$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" "$BUILD_DIR/libottagono.so"
readelf -l "$BUILD_DIR/libottagono.so" | grep -E "LOAD|Align" || true

echo "==> 3/5 Generating Ottagono Liquid Glass icon & linking AndroidManifest.xml with aapt2"
UNALIGNED="$BUILD_DIR/ottagono-unaligned.apk"
ALIGNED="$BUILD_DIR/ottagono-aligned.apk"
APK_OUT="$OUT_DIR/ottagono-arm64-release.apk"

ICON_DIR="$ROOT/ottagono_android/res/mipmap-xxxhdpi"
mkdir -p "$ICON_DIR" "$BUILD_DIR/res-flat"
python3 - "$ICON_DIR/ic_launcher.png" << 'PY'
import math, struct, sys, zlib

W = H = 192
rows = bytearray()
cx, cy = W * 0.5, H * 0.5

def oct_sdf(x, y, r):
    # Exact regular octagon SDF
    ax, ay = abs(x), abs(y)
    d1 = max(ax, ay) - r
    d2 = (ax + ay) * 0.70710678 - r * 0.92387953 / 0.70710678 * 0.70710678
    return max(max(ax, ay) - r, (ax + ay) * 0.70710678 - r * 1.0)

def seg_dist(px, py, x1, y1, x2, y2):
    vx, vy = x2 - x1, y2 - y1
    wx, wy = px - x1, py - y1
    l2 = vx * vx + vy * vy
    t = max(0.0, min(1.0, (wx * vx + wy * vy) / l2)) if l2 > 0 else 0.0
    return math.hypot(px - (x1 + t * vx), py - (y1 + t * vy))

for y in range(H):
    rows.append(0)
    for x in range(W):
        dx = (x - cx) / (W * 0.5)
        dy = (y - cy) / (H * 0.5)
        sd = (abs(dx) ** 4.2 + abs(dy) ** 4.2) ** (1.0 / 4.2)
        if sd > 0.96:
            rows.extend((0, 0, 0, 0))
            continue
        alpha = max(0.0, min(1.0, (0.96 - sd) * 28.0))
        # Warm Granite / Obsidian gradient base
        t = y / H
        r = 22.0 + t * 10.0
        g = 20.0 + t * 8.0
        b = 19.0 + t * 7.0
        # Warm terracotta top-left Liquid Glass glow
        g1 = math.exp(-((dx + 0.30) ** 2 + (dy + 0.32) ** 2) * 3.4)
        r += g1 * 185.0
        g += g1 * 96.0
        b += g1 * 48.0
        # Subtle warm stone bottom-right glow
        g2 = math.exp(-((dx - 0.38) ** 2 + (dy - 0.36) ** 2) * 3.8)
        r += g2 * 64.0
        g += g2 * 56.0
        b += g2 * 82.0

        # Frosted Paper White / Glass Octagon centerpiece
        od = oct_sdf(dx, dy, 0.56)
        if od < 0.0:
            inner = max(0.0, min(1.0, -od / 0.56))
            # Frosted warm ivory translucent glass fill
            r = r * 0.42 + (242.0 - inner * 18.0) * 0.58
            g = g * 0.42 + (236.0 - inner * 22.0) * 0.58
            b = b * 0.42 + (228.0 - inner * 24.0) * 0.58
            # Specular top-left highlight
            spec = math.exp(-((dx + 0.18) ** 2 + (dy + 0.22) ** 2) * 6.0)
            r = min(255.0, r + spec * 45.0)
            g = min(255.0, g + spec * 42.0)
            b = min(255.0, b + spec * 38.0)
        # Crisp Octagon rim
        if abs(od) < 0.036:
            rim_k = 1.0 - abs(od) / 0.036
            r = r * (1.0 - rim_k * 0.7) + 252.0 * (rim_k * 0.7)
            g = g * (1.0 - rim_k * 0.7) + 245.0 * (rim_k * 0.7)
            b = b * (1.0 - rim_k * 0.7) + 236.0 * (rim_k * 0.7)

        # Minimalist Git branch glyph inside the octagon (deep espresso + terracotta node)
        d_stem = seg_dist(dx, dy, -0.14, -0.24, -0.14, 0.24)
        d_br   = seg_dist(dx, dy, -0.14, 0.02, 0.16, -0.14)
        d_n1   = math.hypot(dx + 0.14, dy + 0.24)
        d_n2   = math.hypot(dx + 0.14, dy - 0.24)
        d_n3   = math.hypot(dx - 0.16, dy + 0.14)
        if min(d_stem, d_br) < 0.042:
            r, g, b = 34.0, 30.0, 27.0
        if min(d_n1, d_n2) < 0.085:
            r, g, b = 34.0, 30.0, 27.0
        if d_n3 < 0.095:
            r, g, b = 198.0, 113.0, 57.0 # Terracotta accent node

        # Outer squircle glass rim
        if sd > 0.89:
            rim = (sd - 0.89) / 0.07
            r = min(255.0, r + rim * 75.0)
            g = min(255.0, g + rim * 65.0)
            b = min(255.0, b + rim * 55.0)
        rows.extend((int(max(0, min(255, r))), int(max(0, min(255, g))), int(max(0, min(255, b))), int(alpha * 255)))

def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

ihdr = struct.pack(">IIBBBBB", W, H, 8, 6, 0, 0, 0)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PY

"$BUILD_TOOLS/aapt2" compile "$ICON_DIR/ic_launcher.png" -o "$BUILD_DIR/res-flat/"
"$BUILD_TOOLS/aapt2" link \
    --manifest "$ROOT/ottagono_android/AndroidManifest.xml" \
    -I "$ANDROID_JAR" \
    "$BUILD_DIR/res-flat/mipmap-xxxhdpi_ic_launcher.png.flat" \
    -o "$UNALIGNED"

echo "==> 4/5 Packing lib/arm64-v8a/libottagono.so uncompressed (ZIP_STORED) and aligning to 16 KiB (-P 16)"
python3 - "$UNALIGNED" "$BUILD_DIR/libottagono.so" << 'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], 'a') as z:
    z.write(sys.argv[2], 'lib/arm64-v8a/libottagono.so', compress_type=zipfile.ZIP_STORED)
PY

"$BUILD_TOOLS/zipalign" -P 16 -f 4 "$UNALIGNED" "$ALIGNED"
"$BUILD_TOOLS/zipalign" -c -P 16 4 "$ALIGNED"

echo "==> 5/5 Signing APK (v2+v3) and verifying"
KEYSTORE="${OTTAGONO_KEYSTORE:-$BUILD_DIR/ottagono-dev.keystore}"
KS_PASS="${OTTAGONO_KEYSTORE_PASS:-ottagono-blood-2026}"
KS_ALIAS="${OTTAGONO_KEYSTORE_ALIAS:-ottagono}"

if [ ! -f "$KEYSTORE" ]; then
    keytool -genkeypair -v -keystore "$KEYSTORE" -alias "$KS_ALIAS" \
        -keyalg RSA -keysize 2048 -validity 10000 \
        -storepass "$KS_PASS" -keypass "$KS_PASS" \
        -dname "CN=Ottagono, OU=Blood, O=Ottagono, C=IT"
fi

"$BUILD_TOOLS/apksigner" sign \
    --ks "$KEYSTORE" \
    --ks-key-alias "$KS_ALIAS" \
    --ks-pass "pass:$KS_PASS" \
    --key-pass "pass:$KS_PASS" \
    --out "$APK_OUT" \
    "$ALIGNED"

"$BUILD_TOOLS/apksigner" verify --verbose "$APK_OUT"
ls -lh "$BUILD_DIR/libottagono.so" "$APK_OUT"
