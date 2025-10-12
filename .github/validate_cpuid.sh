#!/bin/bash
# Validation script to compare cpuid binary output with system CPU information
# This script verifies that the cpuid binary correctly reports CPU vendor and family/model

set -e -o pipefail

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Counters
TESTS_PASSED=0
TESTS_FAILED=0

# Function to print test results
print_result() {
    local test_name="$1"
    local result="$2"
    local details="$3"
    
    if [ "$result" = "PASS" ]; then
        echo -e "${GREEN}✓ PASS${NC}: $test_name"
        [ -n "$details" ] && echo "  Details: $details"
        ((TESTS_PASSED++))
    else
        echo -e "${RED}✗ FAIL${NC}: $test_name"
        [ -n "$details" ] && echo "  Details: $details"
        ((TESTS_FAILED++))
    fi
}

echo "=========================================="
echo "CPU Validation Test Suite"
echo "=========================================="
echo ""

# Check if cpuid binary exists
if [ ! -f "./cpuid" ]; then
    echo -e "${RED}ERROR: cpuid binary not found${NC}"
    exit 1
fi

# Run cpuid and capture output
echo "Running cpuid binary..."
CPUID_OUTPUT=$(./cpuid)
echo "$CPUID_OUTPUT"
echo ""

# Extract vendor from cpuid output
CPUID_VENDOR=$(echo "$CPUID_OUTPUT" | grep "=vendor=" | cut -d'=' -f3)

# Extract CPU family, model, stepping from cpuid output
CPUID_FAMILY=$(echo "$CPUID_OUTPUT" | grep "=family=" | cut -d'=' -f3)
CPUID_MODEL=$(echo "$CPUID_OUTPUT" | grep "=model=" | cut -d'=' -f3)
CPUID_STEPPING=$(echo "$CPUID_OUTPUT" | grep "=stepping=" | cut -d'=' -f3)
CPUID_EXTFAMILY=$(echo "$CPUID_OUTPUT" | grep "=extfamily=" | cut -d'=' -f3)
CPUID_EXTMODEL=$(echo "$CPUID_OUTPUT" | grep "=extmodel=" | cut -d'=' -f3)

echo "=========================================="
echo "System Information Comparison"
echo "=========================================="
echo ""

# Get system vendor from /proc/cpuinfo
if [ -f /proc/cpuinfo ]; then
    SYSTEM_VENDOR=$(grep -m1 "vendor_id" /proc/cpuinfo | awk '{print $3}' | tr '[:upper:]' '[:lower:]')
    
    # Get CPU family, model, stepping from /proc/cpuinfo
    SYSTEM_FAMILY=$(grep -m1 "cpu family" /proc/cpuinfo | awk '{print $4}')
    SYSTEM_MODEL=$(grep -m1 "model" /proc/cpuinfo | grep -v "model name" | awk '{print $3}')
    SYSTEM_STEPPING=$(grep -m1 "stepping" /proc/cpuinfo | awk '{print $3}')
    
    echo "System Info from /proc/cpuinfo:"
    echo "  Vendor: $SYSTEM_VENDOR"
    echo "  Family: $SYSTEM_FAMILY"
    echo "  Model: $SYSTEM_MODEL"
    echo "  Stepping: $SYSTEM_STEPPING"
    echo ""
    
    echo "CPUID Binary Output:"
    echo "  Vendor: $CPUID_VENDOR"
    echo "  Family: $CPUID_FAMILY"
    echo "  Model: $CPUID_MODEL"
    echo "  Stepping: $CPUID_STEPPING"
    echo "  Extended Family: $CPUID_EXTFAMILY"
    echo "  Extended Model: $CPUID_EXTMODEL"
    echo ""
else
    echo -e "${YELLOW}WARNING: /proc/cpuinfo not available${NC}"
    SYSTEM_VENDOR=""
fi

# Get vendor from lscpu if available
if command -v lscpu &> /dev/null; then
    LSCPU_VENDOR=$(lscpu | grep "Vendor ID:" | awk '{print $3}' | tr '[:upper:]' '[:lower:]' || true)
    if [ -n "$LSCPU_VENDOR" ]; then
        echo "LSCPU Vendor: $LSCPU_VENDOR"
    else
        echo -e "${YELLOW}WARNING: lscpu does not show Vendor ID${NC}"
    fi
    echo ""
else
    echo -e "${YELLOW}WARNING: lscpu command not available${NC}"
    LSCPU_VENDOR=""
fi

echo "=========================================="
echo "Validation Tests"
echo "=========================================="
echo ""

# Test 1: Vendor validation against /proc/cpuinfo
if [ -n "$SYSTEM_VENDOR" ]; then
    # Normalize vendor names (GenuineIntel -> intel, AuthenticAMD -> amd)
    NORMALIZED_SYSTEM_VENDOR=""
    if [[ "$SYSTEM_VENDOR" == "genuineintel" ]]; then
        NORMALIZED_SYSTEM_VENDOR="intel"
    elif [[ "$SYSTEM_VENDOR" == "authenticamd" ]]; then
        NORMALIZED_SYSTEM_VENDOR="amd"
    fi
    
    if [ "$CPUID_VENDOR" = "$NORMALIZED_SYSTEM_VENDOR" ]; then
        print_result "Vendor match (/proc/cpuinfo)" "PASS" "cpuid=$CPUID_VENDOR, system=$NORMALIZED_SYSTEM_VENDOR"
    else
        print_result "Vendor match (/proc/cpuinfo)" "FAIL" "cpuid=$CPUID_VENDOR, system=$NORMALIZED_SYSTEM_VENDOR"
    fi
fi

# Test 2: Vendor validation against lscpu
if [ -n "$LSCPU_VENDOR" ]; then
    NORMALIZED_LSCPU_VENDOR=""
    if [[ "$LSCPU_VENDOR" == "genuineintel" ]]; then
        NORMALIZED_LSCPU_VENDOR="intel"
    elif [[ "$LSCPU_VENDOR" == "authenticamd" ]]; then
        NORMALIZED_LSCPU_VENDOR="amd"
    fi
    
    if [ "$CPUID_VENDOR" = "$NORMALIZED_LSCPU_VENDOR" ]; then
        print_result "Vendor match (lscpu)" "PASS" "cpuid=$CPUID_VENDOR, lscpu=$NORMALIZED_LSCPU_VENDOR"
    else
        print_result "Vendor match (lscpu)" "FAIL" "cpuid=$CPUID_VENDOR, lscpu=$NORMALIZED_LSCPU_VENDOR"
    fi
fi

# Test 3: CPU Family validation
if [ -n "$SYSTEM_FAMILY" ] && [ -n "$CPUID_FAMILY" ]; then
    # Calculate display family (family + extfamily for AMD/Intel)
    DISPLAY_FAMILY=$((CPUID_FAMILY + CPUID_EXTFAMILY))
    
    if [ "$DISPLAY_FAMILY" = "$SYSTEM_FAMILY" ]; then
        print_result "CPU Family match" "PASS" "cpuid=$DISPLAY_FAMILY, system=$SYSTEM_FAMILY"
    else
        print_result "CPU Family match" "FAIL" "cpuid=$DISPLAY_FAMILY (base=$CPUID_FAMILY + ext=$CPUID_EXTFAMILY), system=$SYSTEM_FAMILY"
    fi
fi

# Test 4: CPU Model validation
if [ -n "$SYSTEM_MODEL" ] && [ -n "$CPUID_MODEL" ]; then
    # Calculate display model (model + (extmodel << 4))
    DISPLAY_MODEL=$((CPUID_MODEL + (CPUID_EXTMODEL << 4)))
    
    if [ "$DISPLAY_MODEL" = "$SYSTEM_MODEL" ]; then
        print_result "CPU Model match" "PASS" "cpuid=$DISPLAY_MODEL, system=$SYSTEM_MODEL"
    else
        print_result "CPU Model match" "FAIL" "cpuid=$DISPLAY_MODEL (base=$CPUID_MODEL + ext=$CPUID_EXTMODEL), system=$SYSTEM_MODEL"
    fi
fi

# Test 5: CPU Stepping validation
if [ -n "$SYSTEM_STEPPING" ] && [ -n "$CPUID_STEPPING" ]; then
    if [ "$CPUID_STEPPING" = "$SYSTEM_STEPPING" ]; then
        print_result "CPU Stepping match" "PASS" "cpuid=$CPUID_STEPPING, system=$SYSTEM_STEPPING"
    else
        print_result "CPU Stepping match" "FAIL" "cpuid=$CPUID_STEPPING, system=$SYSTEM_STEPPING"
    fi
fi

# Test 6: Verify cpuid binary produces valid output format
if echo "$CPUID_OUTPUT" | grep -q "^+"; then
    print_result "Output format (class definition)" "PASS" "Found class definition line"
else
    print_result "Output format (class definition)" "FAIL" "Missing class definition line"
fi

if echo "$CPUID_OUTPUT" | grep -q "^=vendor="; then
    print_result "Output format (vendor variable)" "PASS" "Found vendor variable"
else
    print_result "Output format (vendor variable)" "FAIL" "Missing vendor variable"
fi

if echo "$CPUID_OUTPUT" | grep -q "^@features="; then
    print_result "Output format (features array)" "PASS" "Found features array"
else
    print_result "Output format (features array)" "FAIL" "Missing features array"
fi

# Test 7: Verify some common CPU features are detected
FEATURES=$(echo "$CPUID_OUTPUT" | grep "@features=" | sed "s/@features= { //g" | sed "s/ }//g")

# Check for FPU (should be present on all modern x86 CPUs)
if echo "$FEATURES" | grep -q "'fpu'"; then
    print_result "Feature detection (FPU)" "PASS" "FPU feature detected"
else
    print_result "Feature detection (FPU)" "FAIL" "FPU feature not detected (expected on all x86 CPUs)"
fi

# Check for TSC (should be present on all modern x86 CPUs)
if echo "$FEATURES" | grep -q "'tsc'"; then
    print_result "Feature detection (TSC)" "PASS" "TSC feature detected"
else
    print_result "Feature detection (TSC)" "FAIL" "TSC feature not detected (expected on all x86 CPUs)"
fi

echo ""
echo "=========================================="
echo "Test Summary"
echo "=========================================="
echo -e "Tests Passed: ${GREEN}$TESTS_PASSED${NC}"
echo -e "Tests Failed: ${RED}$TESTS_FAILED${NC}"
echo ""

if [ $TESTS_FAILED -eq 0 ]; then
    echo -e "${GREEN}All validation tests passed!${NC}"
    exit 0
else
    echo -e "${RED}Some validation tests failed!${NC}"
    exit 1
fi