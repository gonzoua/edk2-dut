# DUTs for EDK2 Development

## Overview

This repo contains platform files that can be used to generate EDK2 firmware for
QEMU-based ARM64 and 664 virtual machines.

The targets can be used to quickly test new functionality using publicly
available targets or to share a reproducer/test for EDK2 pull requests.

The platform files are supported on "best effort" and may get out of sync with
the lated EDK2 codebase.

## Dev Environment

### Host

```
docker run --rm -ti -v "${HOME}":"${HOME}" \
    -e EDK2_DOCKER_USER_HOME="${HOME}" \
    -v $(pwd):/host -w /host \
    --name edk2-ubuntu-dev \
    ghcr.io/tianocore/containers/ubuntu-22-dev:latest /bin/bash
```

### Container

```
export WORKSPACE=$(pwd)
export EDK_TOOLS_PATH=/host/edk2/BaseTools
source edk2/edksetup.sh
make -j$(nproc) -C edk2/BaseTools
export PACKAGES_PATH=/host/edk2:/host/edk2-dut
```

## ARM64

Arm64Dut is a fork of the ArmVirtPkg/ArmVirtQemu platform.

### Build

```
build -t GCC -a AARCH64 -p edk2-dut/Arm64Dut.dsc
```

### Run

```
B=DEBUG_GCC

export CODE=Build/Arm64Dut/$B/FV/QEMU_EFI.fd
export VARS=Build/Arm64Dut/$B/FV/QEMU_VARS.fd

dd of="QEMU_EFI-pflash.raw" if="/dev/zero" bs=1M count=64
dd of="QEMU_EFI-pflash.raw" if="${CODE}" conv=notrunc
dd of="QEMU_VARS-pflash.raw" if="/dev/zero" bs=1M count=64
dd of="QEMU_VARS-pflash.raw" if="${VARS}" conv=notrunc

qemu-system-aarch64 -m 4G -cpu cortex-a57 -M virt -nographic \
       -drive file=QEMU_EFI-pflash.raw,format=raw,if=pflash \
       -drive file=QEMU_VARS-pflash.raw,format=raw,if=pflash
```

## X64

X64Dut is a fork of the OvmfPkg/OvmfPkgX64 platform.

### Build

```
build -t GCC -a X64 -p edk2-dut/X64Dut.dsc
```

### Run

```
B=DEBUG_GCC

export CODE=Build/X64Dut/$B/FV/OVMF_CODE.fd
export VARS=Build/X64Dut/$B/FV/OVMF_VARS.fd

qemu-system-x86_64 \
  -drive if=none,id=code,format=raw,file=${CODE},readonly=on \
  -drive if=none,id=vars,format=raw,file=${VARS},snapshot=on \
  -drive file=fat:rw:root,id=fat1,format=vvfat \
  -machine q35,cxl=on,pflash0=code,pflash1=vars \
  -display none -nographic
```
