#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// Register indices for CPUID output
#define EAX 0
#define EBX 1
#define ECX 2
#define EDX 3

// CPU signature bit masks and shifts
#define STEPPING_MASK   0xf
#define STEPPING_SHIFT  0
#define MODEL_MASK      0xf
#define MODEL_SHIFT     4
#define FAMILY_MASK     0xf
#define FAMILY_SHIFT    8
#define TYPE_MASK       0x3
#define TYPE_SHIFT      12
#define EXTMODEL_MASK   0xf
#define EXTMODEL_SHIFT  16
#define EXTFAMILY_MASK  0xff
#define EXTFAMILY_SHIFT 20

// CPU vendor types
#define VENDOR_UNKNOWN 0
#define VENDOR_INTEL   1
#define VENDOR_AMD     2

// Vendor ID magic numbers (12-byte strings split across EBX, EDX, ECX)
#define INTEL_EBX 0x756e6547  // "Genu"
#define INTEL_EDX 0x49656e69  // "ineI"
#define INTEL_ECX 0x6c65746e  // "ntel"

#define AMD_EBX 0x68747541    // "Auth"
#define AMD_EDX 0x69746e65    // "enti"
#define AMD_ECX 0x444d4163    // "cAMD"

// CPU information structure
typedef struct {
    const char *vendor;
    int type;
    uint32_t maxindex;
    uint32_t model;
    uint32_t family;
    uint32_t signature;
    uint32_t stepping;
    uint32_t proctype;
    uint32_t extmodel;
    uint32_t extfamily;
} cpu_t;

// CPU feature definition
typedef struct {
    const char *name;
    uint32_t reg;
    uint32_t bit;
} cpufeat_t;

/**
 * Execute CPUID instruction with given leaf and subleaf values
 *
 * @param ax    CPUID leaf (EAX input)
 * @param cx    CPUID subleaf (ECX input)
 * @param p     Output array for EAX, EBX, ECX, EDX registers
 *
 * Note: EBX is preserved via ESI to maintain PIC compatibility
 */
static inline void do_cpuid_ex(uint32_t ax, uint32_t cx, uint32_t *p) {
    __asm__ __volatile__(
        "mov %%ebx, %%esi\n\t"
        "cpuid\n\t"
        "xchg %%esi, %%ebx"
        : "=a" (p[EAX]),  // EAX
          "=S" (p[EBX]),  // EBX (via ESI)
          "=c" (p[ECX]),  // ECX
          "=d" (p[EDX])   // EDX
        : "a" (ax), "c" (cx)
    );
}

/**
 * Execute CPUID instruction with given leaf value and subleaf 0
 *
 * CPUID always consumes ECX as the subleaf index, so delegate to
 * do_cpuid_ex() with an explicit subleaf of 0 rather than leaving
 * ECX uninitialized.
 *
 * @param ax    CPUID leaf (EAX input)
 * @param p     Output array for EAX, EBX, ECX, EDX registers
 *
 * Note: EBX is preserved via ESI to maintain PIC compatibility
 */
static inline void do_cpuid(uint32_t ax, uint32_t *p) {
    do_cpuid_ex(ax, 0, p);
}

/**
 * Print CPU features from a feature array
 *
 * A feature reported by more than one leaf (for example stibp and
 * ssbd, reported by both leaf 7 and AMD leaf 0x80000008) is printed
 * only the first time it is seen.
 *
 * @param features  Array of CPU feature definitions (NULL-terminated)
 * @param regs      Register values to check against
 * @param first     Pointer to first-item flag (modified by function)
 */
static void print_features(const cpufeat_t *features, const uint32_t *regs, bool *first) {
    // Names of features printed so far; features are printed in a
    // single pass over all tables, so this can live in the function.
    static const char *printed[512];
    static unsigned int printed_count = 0;

    for (const cpufeat_t *p = features; p->name != NULL; ++p) {
        if ((regs[p->reg] & (1U << p->bit)) != 0) {
            bool seen = false;
            for (unsigned int i = 0; i < printed_count; ++i) {
                if (strcmp(printed[i], p->name) == 0) {
                    seen = true;
                    break;
                }
            }
            if (seen) {
                continue;
            }
            if (printed_count < sizeof(printed) / sizeof(printed[0])) {
                printed[printed_count++] = p->name;
            }
            printf("%s'%s'", *first ? " " : ", ", p->name);
            *first = false;
        }
    }
}

int main(int argc, char *argv[]) {
    (void)argc;  // Unused parameter
    (void)argv;  // Unused parameter
    
    uint32_t regs[4];
    
    // Initialize CPU structure with all fields
    cpu_t cpu = {
        .vendor = "cpu_unknown",
        .type = VENDOR_UNKNOWN,
        .maxindex = 0,
        .model = 0,
        .family = 0,
        .signature = 0,
        .stepping = 0,
        .proctype = 0,
        .extmodel = 0,
        .extfamily = 0
    };

    // Get vendor string (CPUID leaf 0)
    do_cpuid(0, regs);
    cpu.maxindex = regs[EAX];

    // Detect Intel CPU
    if (regs[EBX] == INTEL_EBX && 
        regs[EDX] == INTEL_EDX && 
        regs[ECX] == INTEL_ECX) {
        cpu.vendor = "intel";
        cpu.type = VENDOR_INTEL;
    }

    // Detect AMD CPU
    if (regs[EBX] == AMD_EBX && 
        regs[EDX] == AMD_EDX && 
        regs[ECX] == AMD_ECX) {
        cpu.vendor = "amd";
        cpu.type = VENDOR_AMD;
    }

    printf("+%s\n=vendor=%s\n", cpu.vendor, cpu.vendor);

    // Exit if CPU vendor is unknown
    if (cpu.type == VENDOR_UNKNOWN) {
        return 1;
    }

    // CPU feature flags (CPUID leaf 1, ECX and EDX)
    static const cpufeat_t cpu_features_leaf1[] = {
        // EDX features (CPUID.01H:EDX)
        { "fpu",          EDX,  0 },  // x87 FPU on chip
        { "vme",          EDX,  1 },  // Virtual 8086 mode enhancements
        { "de",           EDX,  2 },  // Debugging extensions
        { "pse",          EDX,  3 },  // Page size extension
        { "tsc",          EDX,  4 },  // Time stamp counter
        { "msr",          EDX,  5 },  // Model specific registers
        { "pae",          EDX,  6 },  // Physical address extension
        { "mce",          EDX,  7 },  // Machine check exception
        { "cx8",          EDX,  8 },  // CMPXCHG8B instruction
        { "apic",         EDX,  9 },  // APIC on chip
        { "sep",          EDX, 11 },  // SYSENTER/SYSEXIT instructions
        { "mtrr",         EDX, 12 },  // Memory type range registers
        { "pge",          EDX, 13 },  // Page global bit
        { "mca",          EDX, 14 },  // Machine check architecture
        { "cmov",         EDX, 15 },  // Conditional move instructions
        { "pat",          EDX, 16 },  // Page attribute table
        { "pse-36",       EDX, 17 },  // 36-bit page size extension
        { "psn",          EDX, 18 },  // Processor serial number
        { "clfsh",        EDX, 19 },  // CLFLUSH instruction
        { "ds",           EDX, 21 },  // Debug store
        { "acpi",         EDX, 22 },  // Thermal monitor and clock control
        { "mmx",          EDX, 23 },  // MMX technology
        { "fxsr",         EDX, 24 },  // FXSAVE/FXRSTOR instructions
        { "sse",          EDX, 25 },  // SSE extensions
        { "sse2",         EDX, 26 },  // SSE2 extensions
        { "ss",           EDX, 27 },  // Self snoop
        { "htt",          EDX, 28 },  // Hyper-threading technology
        { "tm",           EDX, 29 },  // Thermal monitor
        { "ia64",         EDX, 30 },  // IA64 processor emulating x86
        { "pbe",          EDX, 31 },  // Pending break enable
        // ECX features (CPUID.01H:ECX)
        { "sse3",         ECX,  0 },  // SSE3 extensions
        { "pclmulqdq",    ECX,  1 },  // PCLMULQDQ instruction
        { "dtes64",       ECX,  2 },  // 64-bit DS area
        { "monitor",      ECX,  3 },  // MONITOR/MWAIT instructions
        { "ds-cpl",       ECX,  4 },  // CPL qualified debug store
        { "vmx",          ECX,  5 },  // Virtual machine extensions
        { "smx",          ECX,  6 },  // Safer mode extensions
        { "est",          ECX,  7 },  // Enhanced SpeedStep technology
        { "tm2",          ECX,  8 },  // Thermal monitor 2
        { "ssse3",        ECX,  9 },  // Supplemental SSE3
        { "cnxt-id",      ECX, 10 },  // L1 context ID
        { "sdbg",         ECX, 11 },  // Silicon Debug interface
        { "fma",          ECX, 12 },  // Fused multiply-add
        { "cx16",         ECX, 13 },  // CMPXCHG16B instruction
        { "xtpr",         ECX, 14 },  // xTPR update control
        { "pdcm",         ECX, 15 },  // Perfmon and debug capability
        { "pcid",         ECX, 17 },  // Process context identifiers
        { "dca",          ECX, 18 },  // Direct cache access
        { "sse41",        ECX, 19 },  // SSE4.1 extensions
        { "sse42",        ECX, 20 },  // SSE4.2 extensions
        { "x2apic",       ECX, 21 },  // x2APIC support
        { "movbe",        ECX, 22 },  // MOVBE instruction
        { "popcnt",       ECX, 23 },  // POPCNT instruction
        { "tsc-deadline", ECX, 24 },  // TSC deadline timer
        { "aes",          ECX, 25 },  // AES instruction set
        { "xsave",        ECX, 26 },  // XSAVE/XRSTOR/XSETBV/XGETBV
        { "osxsave",      ECX, 27 },  // XSAVE enabled by OS
        { "avx",          ECX, 28 },  // Advanced Vector Extensions
        { "f16c",         ECX, 29 },  // F16C (half-precision) FP support
        { "rdrnd",        ECX, 30 },  // RDRAND instruction
        { "hypervisor",   ECX, 31 },  // Running on a hypervisor
        { NULL,           0,    0 }
    };

    // Extended features (CPUID leaf 7, subleaf 0)
    static const cpufeat_t cpu_features_leaf7[] = {
        // EBX features (CPUID.07H:EBX)
        { "fsgsbase",     EBX,  0 },  // RDFSBASE/RDGSBASE/WRFSBASE/WRGSBASE
        { "tsc-adjust",   EBX,  1 },  // IA32_TSC_ADJUST MSR
        { "sgx",          EBX,  2 },  // Software Guard Extensions
        { "bmi1",         EBX,  3 },  // Bit manipulation instruction set 1
        { "hle",          EBX,  4 },  // Hardware Lock Elision
        { "avx2",         EBX,  5 },  // Advanced Vector Extensions 2
        { "fdp-excptn",   EBX,  6 },  // FDP_EXCPTN_ONLY
        { "smep",         EBX,  7 },  // Supervisor Mode Execution Prevention
        { "bmi2",         EBX,  8 },  // Bit manipulation instruction set 2
        { "erms",         EBX,  9 },  // Enhanced REP MOVSB/STOSB
        { "invpcid",      EBX, 10 },  // INVPCID instruction
        { "rtm",          EBX, 11 },  // Restricted Transactional Memory
        { "pqm",          EBX, 12 },  // Platform QoS Monitoring
        { "fpcsds",       EBX, 13 },  // FPU CS and DS deprecated
        { "mpx",          EBX, 14 },  // Memory Protection Extensions
        { "pqe",          EBX, 15 },  // Platform QoS Enforcement
        { "avx512f",      EBX, 16 },  // AVX-512 Foundation
        { "avx512dq",     EBX, 17 },  // AVX-512 Doubleword and Quadword
        { "rdseed",       EBX, 18 },  // RDSEED instruction
        { "adx",          EBX, 19 },  // Multi-precision add-carry instruction
        { "smap",         EBX, 20 },  // Supervisor Mode Access Prevention
        { "avx512ifma",   EBX, 21 },  // AVX-512 Integer FMA
        { "clflushopt",   EBX, 23 },  // CLFLUSHOPT instruction
        { "clwb",         EBX, 24 },  // CLWB instruction
        { "intel-pt",     EBX, 25 },  // Intel Processor Trace
        { "avx512pf",     EBX, 26 },  // AVX-512 Prefetch
        { "avx512er",     EBX, 27 },  // AVX-512 Exponential and Reciprocal
        { "avx512cd",     EBX, 28 },  // AVX-512 Conflict Detection
        { "sha",          EBX, 29 },  // SHA extensions
        { "avx512bw",     EBX, 30 },  // AVX-512 Byte and Word
        { "avx512vl",     EBX, 31 },  // AVX-512 Vector Length Extensions
        // ECX features (CPUID.07H:ECX)
        { "prefetchwt1",  ECX,  0 },  // PREFETCHWT1 instruction
        { "avx512vbmi",   ECX,  1 },  // AVX-512 Vector Bit Manipulation
        { "umip",         ECX,  2 },  // User-mode instruction prevention
        { "pku",          ECX,  3 },  // Memory Protection Keys for user-mode
        { "ospke",        ECX,  4 },  // PKU enabled by OS
        { "waitpkg",      ECX,  5 },  // TPAUSE, UMONITOR, UMWAIT instructions
        { "avx512vbmi2",  ECX,  6 },  // AVX-512 Vector Bit Manipulation 2
        { "cet-ss",       ECX,  7 },  // Control flow enforcement (CET) shadow stack
        { "gfni",         ECX,  8 },  // Galois Field instructions
        { "vaes",         ECX,  9 },  // Vector AES instruction set
        { "vpclmulqdq",   ECX, 10 },  // CLMUL instruction set (VEX-256/EVEX)
        { "avx512vnni",   ECX, 11 },  // AVX-512 Vector Neural Network Instructions
        { "avx512bitalg", ECX, 12 },  // AVX-512 BITALG instructions
        { "tme",          ECX, 13 },  // Total Memory Encryption
        { "avx512vpopcntdq", ECX, 14 }, // AVX-512 Vector Population Count
        { "la57",         ECX, 16 },  // 5-level paging
        { "rdpid",        ECX, 22 },  // RDPID instruction and IA32_TSC_AUX
        { "kl",           ECX, 23 },  // Key Locker
        { "bus-lock-detect", ECX, 24 }, // Bus lock detection
        { "cldemote",     ECX, 25 },  // Cache line demote
        { "movdiri",      ECX, 27 },  // MOVDIRI instruction
        { "movdir64b",    ECX, 28 },  // MOVDIR64B instruction
        { "enqcmd",       ECX, 29 },  // Enqueue Stores
        { "sgx-lc",       ECX, 30 },  // SGX Launch Configuration
        { "pks",          ECX, 31 },  // Protection Keys for supervisor-mode
        // EDX features (CPUID.07H:EDX)
        { "sgx-keys",     EDX,  1 },  // SGX Attestation Services
        { "avx512-4vnniw", EDX, 2 },  // AVX-512 4-register Neural Network Instructions
        { "avx512-4fmaps", EDX, 3 },  // AVX-512 4-register Multiply Accumulation Single precision
        { "fsrm",         EDX,  4 },  // Fast Short REP MOV
        { "uintr",        EDX,  5 },  // User Inter-processor Interrupts
        { "avx512vp2intersect", EDX, 8 }, // AVX-512 VP2INTERSECT
        { "srdbs-ctrl",   EDX,  9 },  // Special Register Buffer Data Sampling Mitigations
        { "mc-clear",     EDX, 10 },  // VERW instruction clears CPU buffers
        { "rtm-always-abort", EDX, 11 }, // RTM transaction always aborts
        { "tsx-force-abort", EDX, 13 }, // TSX_FORCE_ABORT MSR
        { "serialize",    EDX, 14 },  // SERIALIZE instruction
        { "hybrid",       EDX, 15 },  // Hybrid processor
        { "tsxldtrk",     EDX, 16 },  // TSX suspend load address tracking
        { "pconfig",      EDX, 18 },  // Platform configuration
        { "lbr",          EDX, 19 },  // Architectural Last Branch Records
        { "cet-ibt",      EDX, 20 },  // Control flow enforcement (CET) indirect branch tracking
        { "amx-bf16",     EDX, 22 },  // Tile computation on bfloat16 numbers
        { "avx512fp16",   EDX, 23 },  // AVX-512 FP16 instructions
        { "amx-tile",     EDX, 24 },  // Tile architecture
        { "amx-int8",     EDX, 25 },  // Tile computation on 8-bit integers
        { "spec-ctrl",    EDX, 26 },  // Speculation Control (IBRS + IBPB)
        { "stibp",        EDX, 27 },  // Single Thread Indirect Branch Predictor
        { "l1d-flush",    EDX, 28 },  // IA32_FLUSH_CMD MSR
        { "ia32-arch-cap", EDX, 29 }, // IA32_ARCH_CAPABILITIES MSR
        { "ia32-core-cap", EDX, 30 }, // IA32_CORE_CAPABILITIES MSR
        { "ssbd",         EDX, 31 },  // Speculative Store Bypass Disable
        { NULL,           0,    0 }
    };

    // Extended features (CPUID leaf 7, subleaf 1)
    static const cpufeat_t cpu_features_leaf7_sub1[] = {
        // EAX features (CPUID.07H.01H:EAX)
        { "sha512",       EAX,  0 },  // SHA-512 extensions
        { "sm3",          EAX,  1 },  // SM3 hash extensions
        { "sm4",          EAX,  2 },  // SM4 cipher extensions
        { "rao-int",      EAX,  3 },  // Remote Atomic Operations, Integer
        { "avx-vnni",     EAX,  4 },  // AVX VNNI instructions
        { "avx512-bf16",  EAX,  5 },  // AVX-512 BFLOAT16 instructions
        { "lass",         EAX,  6 },  // Linear Address Space Separation
        { "cmpccxadd",    EAX,  7 },  // CMPccXADD instructions
        { "archperfmonext", EAX, 8 }, // Architectural Performance Monitoring Extended
        { "fzrm",         EAX, 10 },  // Fast Zero-length REP MOVSB
        { "fsrs",         EAX, 11 },  // Fast Short REP STOSB
        { "fsrc",         EAX, 12 },  // Fast Short REP CMPSB/SCASB
        { "fred",         EAX, 17 },  // Flexible Return and Event Delivery
        { "lkgs",         EAX, 18 },  // LKGS instruction
        { "wrmsrns",      EAX, 19 },  // WRMSRNS instruction
        { "amx-fp16",     EAX, 21 },  // AMX FP16 support
        { "hreset",       EAX, 22 },  // HRESET instruction
        { "avx-ifma",     EAX, 23 },  // AVX IFMA instructions
        { "lam",          EAX, 26 },  // Linear Address Masking
        { "msrlist",      EAX, 27 },  // RDMSRLIST/WRMSRLIST instructions
        { "movrs",        EAX, 31 },  // MOVRS instruction
        // EBX features (CPUID.07H.01H:EBX)
        { "ia32-ppin",    EBX,  0 },  // IA32_PPIN and IA32_PPIN_CTL MSRs
        // EDX features (CPUID.07H.01H:EDX)
        { "avx-vnni-int8", EDX, 4 },  // AVX VNNI INT8 instructions
        { "avx-ne-convert", EDX, 5 }, // AVX NE CONVERT instructions
        { "amx-complex",  EDX,  8 },  // AMX COMPLEX instructions
        { "avx-vnni-int16", EDX, 10 }, // AVX VNNI INT16 instructions
        { "prefetchiti",  EDX, 14 },  // PREFETCHIT0/1 instructions
        { "user-msr",     EDX, 15 },  // User-mode MSR access
        { "cet-sss",      EDX, 18 },  // CET Supervisor Shadow Stacks
        { NULL,           0,    0 }
    };

    // Extended features (CPUID leaf 7, subleaf 2)
    static const cpufeat_t cpu_features_leaf7_sub2[] = {
        // EDX features (CPUID.07H.02H:EDX)
        { "psfd",         EDX,  0 },  // Predictive Store Forward Disable
        { "ipred-ctrl",   EDX,  1 },  // IPRED_DIS control
        { "rrsba-ctrl",   EDX,  2 },  // RRSBA behavior control
        { "ddpd-u",       EDX,  3 },  // Data Dependent Prefetcher Disable
        { "bhi-ctrl",     EDX,  4 },  // BHI_DIS_S control
        { "mcdt-no",      EDX,  5 },  // MCDT mitigation not needed
        { NULL,           0,    0 }
    };

    // AMD extended features (CPUID leaf 0x80000001)
    static const cpufeat_t cpu_features_amd_ext[] = {
        // EDX features (CPUID.80000001H:EDX) - AMD-specific and extended
        { "syscall",      EDX, 11 },  // SYSCALL/SYSRET instructions
        { "mp",           EDX, 19 },  // Multiprocessor capable
        { "nx",           EDX, 20 },  // Execute disable bit
        { "mmxext",       EDX, 22 },  // AMD MMX extensions
        { "fxsr-opt",     EDX, 25 },  // FXSAVE/FXRSTOR optimizations
        { "pdpe1gb",      EDX, 26 },  // 1GB pages
        { "rdtscp",       EDX, 27 },  // RDTSCP instruction
        { "lm",           EDX, 29 },  // Long mode (x86-64/EM64T)
        { "3dnowext",     EDX, 30 },  // AMD 3DNow! extensions
        { "3dnow",        EDX, 31 },  // AMD 3DNow!
        // ECX features (CPUID.80000001H:ECX) - AMD-specific
        { "lahf-lm",      ECX,  0 },  // LAHF/SAHF in long mode
        { "cmp-legacy",   ECX,  1 },  // Core multi-processing legacy mode
        { "svm",          ECX,  2 },  // Secure Virtual Machine (AMD-V)
        { "extapic",      ECX,  3 },  // Extended APIC space
        { "cr8-legacy",   ECX,  4 },  // CR8 in 32-bit mode
        { "abm",          ECX,  5 },  // Advanced bit manipulation (LZCNT)
        { "sse4a",        ECX,  6 },  // SSE4a
        { "misalignsse",  ECX,  7 },  // Misaligned SSE mode
        { "3dnowprefetch", ECX, 8 },  // PREFETCH/PREFETCHW instructions
        { "osvw",         ECX,  9 },  // OS visible workaround
        { "ibs",          ECX, 10 },  // Instruction based sampling
        { "xop",          ECX, 11 },  // XOP instruction set
        { "skinit",       ECX, 12 },  // SKINIT/STGI instructions
        { "wdt",          ECX, 13 },  // Watchdog timer
        { "lwp",          ECX, 15 },  // Light weight profiling
        { "fma4",         ECX, 16 },  // 4-operand FMA instructions
        { "tce",          ECX, 17 },  // Translation cache extension
        { "nodeid-msr",   ECX, 19 },  // NodeID MSR
        { "tbm",          ECX, 21 },  // Trailing bit manipulation
        { "topoext",      ECX, 22 },  // Topology extensions
        { "perfctr-core", ECX, 23 },  // Core performance counter extensions
        { "perfctr-nb",   ECX, 24 },  // NB performance counter extensions
        { "dbx",          ECX, 26 },  // Data breakpoint extensions
        { "perftsc",      ECX, 27 },  // Performance TSC
        { "pcx-l2i",      ECX, 28 },  // L2I perf counter extensions
        { "monitorx",     ECX, 29 },  // MONITORX/MWAITX instructions
        { "addr-mask-ext", ECX, 30 }, // Address mask extension
        { NULL,           0,    0 }
    };

    // Extended features shared with Intel (CPUID leaf 0x80000001, EDX).
    // Intel defines only this subset of the leaf; the full table above
    // (cpu_features_amd_ext) is AMD specific.
    static const cpufeat_t cpu_features_intel_ext[] = {
        // EDX features (CPUID.80000001H:EDX) - shared subset
        { "syscall",      EDX, 11 },  // SYSCALL/SYSRET instructions
        { "nx",           EDX, 20 },  // Execute disable bit
        { "pdpe1gb",      EDX, 26 },  // 1GB pages
        { "lm",           EDX, 29 },  // Long mode (x86-64/EM64T)
        { NULL,           0,    0 }
    };

    // AMD extended features (CPUID leaf 0x80000008, EBX)
    static const cpufeat_t cpu_features_amd_ext2[] = {
        // EBX features (CPUID.80000008H:EBX)
        { "clzero",       EBX,  0 },  // CLZERO instruction
        { "irperf",       EBX,  1 },  // Instructions retired counter
        { "xsaveerptr",   EBX,  2 },  // XSAVE/XRSTOR error pointers
        { "invlpgb",      EBX,  3 },  // INVLPGB/TLBSYNC instructions
        { "rdpru",        EBX,  4 },  // RDPRU instruction
        { "mba",          EBX,  6 },  // Memory bandwidth allocation
        { "wbnoinvd",     EBX,  9 },  // WBNOINVD instruction
        { "ibpb",         EBX, 12 },  // Indirect branch prediction barrier
        { "ibrs",         EBX, 14 },  // Indirect branch restricted speculation
        { "stibp",        EBX, 15 },  // Single thread indirect branch predictor
        { "ibrs-always-on", EBX, 16 }, // IBRS always enabled
        { "stibp-always-on", EBX, 17 }, // STIBP always enabled
        { "ibrs-pref",    EBX, 18 },  // IBRS preferred
        { "ibrs-same-mode", EBX, 19 }, // IBRS same mode protection
        { "efer-lmsle-unsup", EBX, 20 }, // EFER.LMSLE unsupported
        { "invlpgb-nested", EBX, 21 }, // INVLPGB nested page support
        { "ppin",         EBX, 23 },  // Protected processor inventory number
        { "ssbd",         EBX, 24 },  // Speculative store bypass disable
        { "ssbd-virt-spec-ctrl", EBX, 25 }, // VIRT_SPEC_CTRL MSR
        { "ssbd-not-required", EBX, 26 }, // SSBD not required
        { "cppc",         EBX, 27 },  // Collaborative processor performance control
        { "psfd",         EBX, 28 },  // Predictive store forward disable
        { "btc-no",       EBX, 29 },  // Not vulnerable to BTC
        { "ibpb-ret",     EBX, 30 },  // IBPB clears return address predictor
        { "brs",          EBX, 31 },  // Branch sampling
        { NULL,           0,    0 }
    };

    // Get processor info and feature bits (CPUID leaf 1)
    do_cpuid(1, regs);

    // Extract CPU signature fields (CPUID leaf 1, EAX register)
    cpu.signature = regs[EAX];
    cpu.stepping  = (regs[EAX] >> STEPPING_SHIFT)  & STEPPING_MASK;
    cpu.model     = (regs[EAX] >> MODEL_SHIFT)     & MODEL_MASK;
    cpu.family    = (regs[EAX] >> FAMILY_SHIFT)    & FAMILY_MASK;
    cpu.proctype  = (regs[EAX] >> TYPE_SHIFT)      & TYPE_MASK;
    cpu.extmodel  = (regs[EAX] >> EXTMODEL_SHIFT)  & EXTMODEL_MASK;
    cpu.extfamily = (regs[EAX] >> EXTFAMILY_SHIFT) & EXTFAMILY_MASK;

    // Get extended features (CPUID leaf 7, subleaf 0) if supported
    uint32_t regs_leaf7[4] = {0};
    uint32_t max_subleaf = 0;
    if (cpu.maxindex >= 7) {
        do_cpuid_ex(7, 0, regs_leaf7);
        // EAX contains the maximum subleaf number
        max_subleaf = regs_leaf7[EAX];
    }

    // Get extended features (CPUID leaf 7, subleaf 1) if supported
    uint32_t regs_leaf7_sub1[4] = {0};
    if (cpu.maxindex >= 7 && max_subleaf >= 1) {
        do_cpuid_ex(7, 1, regs_leaf7_sub1);
    }

    // Get extended features (CPUID leaf 7, subleaf 2) if supported
    uint32_t regs_leaf7_sub2[4] = {0};
    if (cpu.maxindex >= 7 && max_subleaf >= 2) {
        do_cpuid_ex(7, 2, regs_leaf7_sub2);
    }

    // Get extended features (CPUID leaf 0x80000001) if supported.
    // The leaf exists on both Intel and AMD; which feature table
    // applies to its results depends on the vendor.
    uint32_t regs_ext[4] = {0};
    uint32_t max_ext_leaf = 0;
    {
        // First check maximum extended leaf. Use a separate register
        // array so the leaf 1 results in regs are preserved; they are
        // needed later to print the leaf 1 feature list.
        uint32_t regs_max_ext[4] = {0};
        do_cpuid(0x80000000, regs_max_ext);
        max_ext_leaf = regs_max_ext[EAX];

        if (max_ext_leaf >= 0x80000001) {
            do_cpuid(0x80000001, regs_ext);
        }
    }

    // Get AMD extended features 2 (CPUID leaf 0x80000008) if supported
    uint32_t regs_amd_ext2[4] = {0};
    if (cpu.type == VENDOR_AMD && max_ext_leaf >= 0x80000008) {
        do_cpuid(0x80000008, regs_amd_ext2);
    }

    // Print CPU features using helper function
    bool first = true;
    printf("@features= {");
    
    // Print CPU features from leaf 1
    print_features(cpu_features_leaf1, regs, &first);
    
    // Print CPU features from leaf 7, subleaf 0 (if supported)
    if (cpu.maxindex >= 7) {
        print_features(cpu_features_leaf7, regs_leaf7, &first);
    }

    // Print CPU features from leaf 7, subleaf 1 (if supported)
    if (cpu.maxindex >= 7 && max_subleaf >= 1) {
        print_features(cpu_features_leaf7_sub1, regs_leaf7_sub1, &first);
    }

    // Print CPU features from leaf 7, subleaf 2 (if supported)
    if (cpu.maxindex >= 7 && max_subleaf >= 2) {
        print_features(cpu_features_leaf7_sub2, regs_leaf7_sub2, &first);
    }

    // Print AMD extended features (CPUID 0x80000001)
    if (cpu.type == VENDOR_AMD && max_ext_leaf >= 0x80000001) {
        print_features(cpu_features_amd_ext, regs_ext, &first);
    }

    // Print Intel extended features (CPUID 0x80000001)
    if (cpu.type == VENDOR_INTEL && max_ext_leaf >= 0x80000001) {
        print_features(cpu_features_intel_ext, regs_ext, &first);
    }

    // Print AMD extended features 2 (CPUID 0x80000008)
    if (cpu.type == VENDOR_AMD && max_ext_leaf >= 0x80000008) {
        print_features(cpu_features_amd_ext2, regs_amd_ext2, &first);
    }

    printf(" }\n");

    // Calculate display family and model according to Intel/AMD specification
    // For family == 0x0F: display_family = family + extfamily
    // For family == 0x0F: display_model = model + (extmodel << 4)
    uint32_t display_family = cpu.family;
    uint32_t display_model = cpu.model;
    
    if (cpu.family == 0x0F) {
        display_family = cpu.family + cpu.extfamily;
        display_model = cpu.model + (cpu.extmodel << 4);
    } else if (cpu.family == 0x06) {
        // Intel uses extended model for family 6 as well
        display_model = cpu.model + (cpu.extmodel << 4);
    }

    // Print CPU information
    printf("=%s=%u\n", "signature", cpu.signature);
    printf("=%s=%u\n", "stepping", cpu.stepping);
    printf("=%s=%u\n", "model", display_model);
    printf("=%s=%u\n", "family", display_family);

    return 0;
}
