#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// Register indices for CPUID output
#define EAX 0
#define EBX 1
#define ECX 2
#define EDX 3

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
    uint32_t brand;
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
 * Execute CPUID instruction with given leaf value
 * 
 * @param ax    CPUID leaf (EAX input)
 * @param p     Output array for EAX, EBX, ECX, EDX registers
 * 
 * Note: EBX is preserved via ESI to maintain PIC compatibility
 */
static inline void do_cpuid(uint32_t ax, uint32_t *p) {
    __asm__ __volatile__(
        "mov %%ebx, %%esi\n\t"
        "cpuid\n\t"
        "xchg %%esi, %%ebx"
        : "=a" (p[EAX]),  // EAX
          "=S" (p[EBX]),  // EBX (via ESI)
          "=c" (p[ECX]),  // ECX
          "=d" (p[EDX])   // EDX
        : "a" (ax)
    );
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
        .brand = 0,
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
    static const cpufeat_t cpu_features[] = {
        // EDX features
        { "fpu",          EDX,  0 },
        { "vme",          EDX,  1 },
        { "de",           EDX,  2 },
        { "pse",          EDX,  3 },
        { "tsc",          EDX,  4 },
        { "msr",          EDX,  5 },
        { "pae",          EDX,  6 },
        { "mce",          EDX,  7 },
        { "cx8",          EDX,  8 },
        { "apic",         EDX,  9 },
        { "sep",          EDX, 11 },
        { "mtrr",         EDX, 12 },
        { "pge",          EDX, 13 },
        { "mca",          EDX, 14 },
        { "cmov",         EDX, 15 },
        { "pat",          EDX, 16 },
        { "pse-36",       EDX, 17 },
        { "psn",          EDX, 18 },
        { "clfsh",        EDX, 19 },
        { "ds",           EDX, 21 },
        { "acpi",         EDX, 22 },
        { "mmx",          EDX, 23 },
        { "fxsr",         EDX, 24 },
        { "sse",          EDX, 25 },
        { "sse2",         EDX, 26 },
        { "ss",           EDX, 27 },
        { "htt",          EDX, 28 },
        { "tm",           EDX, 29 },
        { "ia64",         EDX, 30 },
        { "pbe",          EDX, 31 },
        // ECX features
        { "sse3",         ECX,  0 },
        { "pclmulqdq",    ECX,  1 },
        { "dtes64",       ECX,  2 },
        { "monitor",      ECX,  3 },
        { "ds-cpl",       ECX,  4 },
        { "vmx",          ECX,  5 },
        { "smx",          ECX,  6 },
        { "est",          ECX,  7 },
        { "tm2",          ECX,  8 },
        { "ssse3",        ECX,  9 },
        { "cnxt-id",      ECX, 10 },
        { "fma",          ECX, 12 },
        { "cx16",         ECX, 13 },
        { "xtpr",         ECX, 14 },
        { "pdcm",         ECX, 15 },
        { "pcid",         ECX, 17 },
        { "dca",          ECX, 18 },
        { "sse41",        ECX, 19 },
        { "sse42",        ECX, 20 },
        { "x2apic",       ECX, 21 },
        { "movbe",        ECX, 22 },
        { "popcnt",       ECX, 23 },
        { "tsc-deadline", ECX, 24 },
        { "aes",          ECX, 25 },
        { "xsave",        ECX, 26 },
        { "osxsave",      ECX, 27 },
        { "avx",          ECX, 28 },
        { "f16c",         ECX, 29 },
        { "rdrnd",        ECX, 30 },
        { "hypervisor",   ECX, 31 },
        { NULL,           0,    0 }
    };

    // Get processor info and feature bits (CPUID leaf 1)
    do_cpuid(1, regs);

    // Extract CPU signature fields (CPUID leaf 1, EAX register)
    // Bits 3:0   - Stepping ID
    // Bits 7:4   - Model
    // Bits 11:8  - Family ID
    // Bits 13:12 - Processor Type
    // Bits 19:16 - Extended Model ID
    // Bits 27:20 - Extended Family ID
    cpu.signature = regs[EAX];
    cpu.stepping  = (regs[EAX] >> 0)  & 0xf;   // 4 bits
    cpu.model     = (regs[EAX] >> 4)  & 0xf;   // 4 bits
    cpu.family    = (regs[EAX] >> 8)  & 0xf;   // 4 bits
    cpu.brand     = (regs[EAX] >> 12) & 0x3;   // 2 bits (Processor Type)
    cpu.extmodel  = (regs[EAX] >> 16) & 0xf;   // 4 bits
    cpu.extfamily = (regs[EAX] >> 20) & 0xff;  // 8 bits

    // Print CPU features
    bool first = true;
    printf("@features= {");
    for (const cpufeat_t *p = cpu_features; p->name != NULL; ++p) {
        if ((regs[p->reg] & (1U << p->bit)) != 0) {
            printf("%s'%s'", first ? " " : ", ", p->name);
            first = false;
        }
    }
    printf(" }\n");

    // Print CPU information
    printf("=%s=%u\n", "signature", cpu.signature);
    printf("=%s=%u\n", "stepping", cpu.stepping);
    printf("=%s=%u\n", "model", cpu.model);
    printf("=%s=%u\n", "family", cpu.family);
    printf("=%s=%u\n", "brand", cpu.brand);
    printf("=%s=%u\n", "extmodel", cpu.extmodel);
    printf("=%s=%u\n", "extfamily", cpu.extfamily);

    return 0;
}
