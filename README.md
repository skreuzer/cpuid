# cpuid

CFEngine module for calling CPUID on x86/x86-64 processors

## Platform Requirements

This module is designed for **x86 and x86-64 architectures only** and supports:
- **Intel processors** (Pentium and newer)
- **AMD processors** (K5 and newer)

The module will not compile or run on ARM, RISC-V, PowerPC, or other non-x86 architectures.

## Supported CPUID Features

This module queries the following CPUID leaves to provide comprehensive CPU information:

### Basic CPU Information (Leaf 0x00000000)
- CPU vendor identification (Intel/AMD)
- Maximum supported standard CPUID leaf

### Processor Info & Feature Bits (Leaf 0x00000001)
- **CPU Signature**: Family, Model, Stepping, Brand ID
- **Standard Features** (180+ flags including):
  - **Basic**: FPU, TSC, MSR, APIC, MTRR
  - **SIMD Extensions**: MMX, SSE, SSE2, SSE3, SSSE3, SSE4.1, SSE4.2
  - **Advanced**: AVX, AES-NI, RDRAND, F16C, FMA
  - **Virtualization**: VMX (Intel VT-x), Hypervisor detection
  - **Security**: NX bit, SMEP, SMAP

### Extended Features (Leaf 0x00000007, Subleaf 0)
- **Modern Instruction Sets**:
  - AVX2, AVX-512 variants (F, DQ, IFMA, PF, ER, CD, BW, VL, VBMI, VNNI, etc.)
  - BMI1/BMI2, ADX, SHA extensions
  - AMX (Advanced Matrix Extensions): Tile, BF16, INT8
- **Security Features**:
  - SGX (Software Guard Extensions)
  - CET (Control-flow Enforcement Technology): Shadow Stack, IBT
  - Speculation controls: IBRS, STIBP, SSBD, L1D_FLUSH
- **Performance**: TSX (HLE, RTM), MPX, FSRM
- **Memory**: 5-level paging (LA57), PKU, CLWB, CLFLUSHOPT

### AMD Extended Features (Leaf 0x80000001)
- **AMD-Specific Instructions**:
  - 3DNow!, 3DNow! Extended, MMX Extended
  - SSE4a, XOP, FMA4, TBM
  - SYSCALL/SYSRET, RDTSCP
- **AMD Virtualization**: SVM (AMD-V), Nested Paging
- **Long Mode**: x86-64 support, 1GB pages
- **Advanced Features**: ABM (LZCNT), MONITORX/MWAITX

### AMD Extended Features 2 (Leaf 0x80000008, EBX)
- **Modern AMD Features**:
  - CLZERO, RDPRU, WBNOINVD
  - INVLPGB/TLBSYNC instructions
  - Memory Bandwidth Allocation (MBA)
- **Security Mitigations**:
  - IBPB (Indirect Branch Prediction Barrier)
  - IBRS (Indirect Branch Restricted Speculation)
  - STIBP (Single Thread Indirect Branch Predictor)
  - SSBD (Speculative Store Bypass Disable)
  - BTC-NO (Branch Type Confusion mitigation)
- **Performance**: CPPC (Collaborative Processor Performance Control)

### Output Format

The module outputs data in CFEngine module protocol format:
- `+vendor` - Creates a class for the CPU vendor (e.g., `+intel`, `+amd`)
- `=vendor=intel` - Sets a variable with the vendor name
- `@features= { 'fpu', 'sse', 'avx', ... }` - Array of supported CPU features
- `=signature=`, `=family=`, `=model=`, `=stepping=` - CPU identification numbers

## Installation

### Linux (Ubuntu/Debian)

Ensure you have build-essential installed:

    sudo apt-get install build-essential
    sudo make install

### FreeBSD

Install GNU make and build:

    sudo pkg install gmake
    gmake
    sudo gmake install

### NetBSD

Install GNU make and build:

    sudo pkgin install gmake
    gmake
    sudo gmake install

### OpenBSD

Install GNU make and build:

    sudo pkg_add gmake
    gmake
    sudo gmake install

## Example Usage

    body common control
    {
        bundlesequence => { "identify_cpu" };
    }

    bundle agent identify_cpu
    {
        classes:

            "has_avx_support" expression => strcmp("avx", "$(cpuid.features)");

        commands:

            any::

                "/var/cfengine/modules/cpuid"
                    comment => "Retrieve CPU vendor and processor features",
                    module => "true";

        reports:

            any::

                "$(cpuid.features)";

            intel::

                "this host has an $(cpuid.vendor) processor";

            has_avx_support::

                "this host supports the avx instruction set";
    }

    sudo /var/cfengine/bin/cf-agent -K -f ./cpuid_example.cf
    R: this host has an intel processor
    R: EAX=1 Features:
    R:      fpu
    R:      vme
    R:      de
    R:      pse
    R:      tsc
    R:      msr
    R:      pae
    R:      mce
    R:      cx8
    ... snip ...
    R: this host supports the avx instruction set

[![CI](https://github.com/skreuzer/cpuid/actions/workflows/ci.yml/badge.svg)](https://github.com/skreuzer/cpuid/actions/workflows/ci.yml)
