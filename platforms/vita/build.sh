#!/bin/sh
# Inside the VitaSDK container, with /out as the sole writable directory.
set -eu
if [ "$1" = build ]; then
    cmake -S /source/engine -B /out -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DCMAKE_BUILD_TYPE=MinSizeRel \
        -DCMAKE_CXX_FLAGS_MINSIZEREL="-Os -DNDEBUG -ffunction-sections -fdata-sections -fstack-usage" \
        -DCMAKE_C_FLAGS_MINSIZEREL="-Os -DNDEBUG -ffunction-sections -fdata-sections" \
        -DBEYOND_VERSION="$2" -DBEYOND_PACK=/out/beyond.pack -DBEYOND_SCRIPTS=/source/game \
        -DBEYOND_OFFLINE=ON -DBEYOND_SDL_FLAT=ON -DBEYOND_SDL_PAGES_MB=32
    cmake --build /out --target beyond --parallel "$3"
    elf=beyond
else
    elf=input.elf
fi

# Check the linked program before removing its symbol table. The SDK also supplies a GL driver,
# so a successful link alone would say little about which one can draw on the handheld.
arm-vita-eabi-readelf -h -A "$elf" > abi.txt
grep -E 'Class:.*ELF32' abi.txt
grep -E 'Data:.*little endian' abi.txt
grep -E 'Machine:.*ARM' abi.txt
grep -E 'Flags:.*EABI.*hard-float ABI' abi.txt
grep -E 'Tag_CPU_arch: v7$' abi.txt
grep -E 'Tag_CPU_arch_profile: Application' abi.txt
grep -E 'Tag_ABI_VFP_args: VFP registers' abi.txt
arm-vita-eabi-nm -C --defined-only "$elf" > symbols.txt
for name in 'beyond::game_scripts' beyond_pack SDL_RenderGeometry VITA_GXM_RenderDriver sceGxmDraw sceAudioOutOutput \
            sceCtrlPeekBufferPositive2 _newlib_heap_size_user sceUserMainThreadStackSize; do
    grep -F " $name" symbols.txt
done
if grep -E ' (vglInit|shark_init|sceShaccCg)' symbols.txt; then
    echo "The Vita build must use SDL GXM without an external shader compiler." >&2
    exit 1
fi
arm-vita-eabi-size "$elf"
vita-elf-create -s "$elf" beyond.velf
vita-make-fself -s beyond.velf eboot.bin
vita-mksfoex -s "TITLE_ID=$4" -s "CONTENT_ID=$5" -s "APP_VER=$6" -s "VERSION=$6" -s "STITLE=Infinity and Beyond" "$7" param.sfo
