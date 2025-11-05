#!/bin/bash
# Benchmark script for bar archiver parallel vs sequential performance

set -e

# Configuration
TEST_DIR="benchmark_test_data"
ARCHIVE="test_archive.bar"
EXTRACT_DIR="extracted"
NUM_FILES=100
FILE_SIZE=$((1024 * 100))  # 100KB per file

echo "=== Bar Archiver Benchmark ==="
echo ""

# Clean up any previous test data
cleanup() {
    rm -rf "$TEST_DIR" "$ARCHIVE" "$EXTRACT_DIR"
}

# Create test data
create_test_data() {
    echo "Creating test data: $NUM_FILES files of ${FILE_SIZE} bytes each..."
    mkdir -p "$TEST_DIR"

    for i in $(seq 1 $NUM_FILES); do
        # Create directories with some structure
        dir="$TEST_DIR/dir_$((i / 10))"
        mkdir -p "$dir"

        # Create file with random data
        dd if=/dev/urandom of="$dir/file_$i.bin" bs=$FILE_SIZE count=1 2>/dev/null
    done

    echo "Test data created: $(du -sh $TEST_DIR | cut -f1)"
    echo ""
}

# Benchmark archive creation
benchmark_add() {
    local threads=$1
    local label=$2

    rm -f "$ARCHIVE"

    echo -n "[$label] Archiving with $threads thread(s)... "

    local start=$(date +%s.%N)
    ../bar a $ARCHIVE "$TEST_DIR" -j $threads 2>&1 | tail -1
    local end=$(date +%s.%N)

    local duration=$(echo "$end - $start" | bc)
    local size=$(du -h "$ARCHIVE" | cut -f1)

    echo "  Time: ${duration}s, Size: $size"
    echo "$duration"
}

# Benchmark extraction
benchmark_extract() {
    local threads=$1
    local label=$2

    rm -rf "$EXTRACT_DIR"

    echo -n "[$label] Extracting with $threads thread(s)... "

    local start=$(date +%s.%N)
    ../bar x $ARCHIVE -o "$EXTRACT_DIR" -j $threads 2>&1 > /dev/null
    local end=$(date +%s.%N)

    local duration=$(echo "$end - $start" | bc)

    echo "  Time: ${duration}s"
    echo "$duration"
}

# Main benchmark
main() {
    trap cleanup EXIT

    cleanup
    create_test_data

    echo "=== Archive Creation Benchmark ==="
    time_seq_add=$(benchmark_add 1 "Sequential")
    time_par_add=$(benchmark_add $(nproc) "Parallel")

    speedup_add=$(echo "scale=2; $time_seq_add / $time_par_add" | bc)
    echo "  Speedup: ${speedup_add}x"
    echo ""

    echo "=== Extraction Benchmark ==="
    time_seq_extract=$(benchmark_extract 1 "Sequential")
    time_par_extract=$(benchmark_extract $(nproc) "Parallel")

    speedup_extract=$(echo "scale=2; $time_seq_extract / $time_par_extract" | bc)
    echo "  Speedup: ${speedup_extract}x"
    echo ""

    echo "=== Summary ==="
    echo "Hardware threads: $(nproc)"
    echo "Archive creation speedup: ${speedup_add}x"
    echo "Extraction speedup: ${speedup_extract}x"
    echo ""

    # Verify correctness
    echo "Verifying extracted data..."
    if diff -r "$TEST_DIR" "$EXTRACT_DIR/$TEST_DIR" > /dev/null 2>&1; then
        echo "  ✓ Verification passed: all files match"
    else
        echo "  ✗ Verification failed: files differ"
        exit 1
    fi
}

main
