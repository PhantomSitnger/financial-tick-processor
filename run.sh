#!/bin/bash

INPUT_DIR="data"
OUTPUT_DIR="report"
THREADS=4
QUEUE_SIZE=10
CLEAN=0

usage() {
    echo "Usage: $0 -i <input_dir> -o <output_dir> -n <threads> -q <queue_size> [-c] [-h]"
    exit 10
}

cleanup() {
    kill "$(jobs -p)" 2>/dev/null || true
    rm -f dispatcher.pid /tmp/os_fifo
}

check_deps() {
    for cmd in gcc make; do
        if ! command -v "$cmd" &>/dev/null; then
            echo "Error: $cmd not installed"
            exit 1
        fi
    done
}

check_input() {
    if [[ ! -d "$1" ]]; then
        echo "Error: Input directory '$1' does not exist"
        exit 40
    fi
    local count
    count=$(find "$1" -maxdepth 1 -name "*.csv" | wc -l)
    if [[ $count -eq 0 ]]; then
        echo "Error: No CSV files found in '$1'"
        exit 40
    fi
}

build_project() {
    if ! make; then
        echo "Error: Build failed"
        exit 1
    fi
}

print_summary() {
    local records=0
    if [[ -f "$OUTPUT_DIR/report.csv" ]]; then
        local lines
        lines=$(wc -l < "$OUTPUT_DIR/report.csv")
        records=$((lines - 1))
    fi
    echo "Exit: $1 | Records: $records | Runtime: $RUNTIME seconds"
}

while getopts ":i:o:n:q:ch" opt; do
    case $opt in
        i) INPUT_DIR="$OPTARG" ;;
        o) OUTPUT_DIR="$OPTARG" ;;
        n) THREADS="$OPTARG" ;;
        q) QUEUE_SIZE="$OPTARG" ;;
        c) CLEAN=1 ;;
        h) usage ;;
        \?) echo "Invalid option: -$OPTARG" >&2; usage ;;
        :) echo "Option -$OPTARG requires an argument" >&2; usage ;;
    esac
done

if [[ $CLEAN -eq 1 ]]; then
    make clean 2>/dev/null || true
    rm -f logs/*.log dispatcher.pid
    exit 0
fi

trap 'cleanup; exit 130' INT TERM
trap cleanup EXIT

check_deps
check_input "$INPUT_DIR"
build_project
mkdir -p "$OUTPUT_DIR" logs  
rm -f "$OUTPUT_DIR/report.txt"

START_TIME=$(date +%s)

./dispatcher "$INPUT_DIR" "$OUTPUT_DIR" "$THREADS" "$QUEUE_SIZE" &
DISP_PID=$!
echo $DISP_PID > dispatcher.pid

wait "$DISP_PID"
EXIT_STATUS=$?

END_TIME=$(date +%s)
RUNTIME=$((END_TIME - START_TIME))

if [[ -f "$OUTPUT_DIR/report.txt" ]]; then
    cat "$OUTPUT_DIR/report.txt"
fi

print_summary "$EXIT_STATUS"
exit "$EXIT_STATUS"