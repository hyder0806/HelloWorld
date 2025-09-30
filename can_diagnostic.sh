#!/bin/bash

# CAN Diagnostic Script for mcp251xfd Issues
# Usage: ./can_diagnostic.sh [can_interface]

CAN_INTERFACE=${1:-can0}
LOG_FILE="/tmp/can_diagnostic_$(date +%Y%m%d_%H%M%S).log"

echo "=== CAN Diagnostic Script ===" | tee $LOG_FILE
echo "Interface: $CAN_INTERFACE" | tee -a $LOG_FILE
echo "Timestamp: $(date)" | tee -a $LOG_FILE
echo "" | tee -a $LOG_FILE

# Function to run command and log output
run_cmd() {
    echo ">>> $1" | tee -a $LOG_FILE
    eval $1 2>&1 | tee -a $LOG_FILE
    echo "" | tee -a $LOG_FILE
}

echo "=== System Information ===" | tee -a $LOG_FILE
run_cmd "uname -a"
run_cmd "cat /proc/version"

echo "=== Kernel Modules ===" | tee -a $LOG_FILE
run_cmd "lsmod | grep -E '(can|mcp|spi)'"

echo "=== Network Interfaces ===" | tee -a $LOG_FILE
run_cmd "ip link show"
run_cmd "ip link show $CAN_INTERFACE"

echo "=== CAN Interface Details ===" | tee -a $LOG_FILE
run_cmd "ip -details link show $CAN_INTERFACE"
run_cmd "cat /sys/class/net/$CAN_INTERFACE/type 2>/dev/null || echo 'Interface not found'"

echo "=== CAN Statistics ===" | tee -a $LOG_FILE
run_cmd "cat /proc/net/can/stats"
run_cmd "ip -statistics link show $CAN_INTERFACE"

if [ -d "/sys/class/net/$CAN_INTERFACE/statistics" ]; then
    echo "=== Interface Statistics ===" | tee -a $LOG_FILE
    for stat in rx_packets tx_packets rx_errors tx_errors rx_dropped tx_dropped; do
        if [ -f "/sys/class/net/$CAN_INTERFACE/statistics/$stat" ]; then
            run_cmd "echo '$stat: $(cat /sys/class/net/$CAN_INTERFACE/statistics/$stat)'"
        fi
    done
fi

echo "=== Kernel Messages (CAN related) ===" | tee -a $LOG_FILE
run_cmd "dmesg | grep -i can | tail -20"
run_cmd "dmesg | grep -i mcp251xfd | tail -10"
run_cmd "dmesg | grep -i spi | tail -10"

echo "=== SPI Information ===" | tee -a $LOG_FILE
if [ -d "/sys/kernel/debug/spi" ]; then
    run_cmd "find /sys/kernel/debug/spi -name 'spi*' -exec cat {} \; 2>/dev/null || echo 'SPI debug not accessible'"
fi

echo "=== CAN Configuration Test ===" | tee -a $LOG_FILE
echo "Testing CAN interface configuration..." | tee -a $LOG_FILE

# Test interface down/up
run_cmd "ip link set $CAN_INTERFACE down"
run_cmd "ip link set $CAN_INTERFACE type can bitrate 500000"
run_cmd "ip link set $CAN_INTERFACE up"
run_cmd "ip link show $CAN_INTERFACE"

echo "=== CAN Tools Test ===" | tee -a $LOG_FILE
if command -v candump >/dev/null 2>&1; then
    echo "Starting 5-second CAN monitor test..." | tee -a $LOG_FILE
    timeout 5s candump $CAN_INTERFACE 2>&1 | tee -a $LOG_FILE
else
    echo "candump not available" | tee -a $LOG_FILE
fi

if command -v cansend >/dev/null 2>&1; then
    echo "Testing CAN transmission..." | tee -a $LOG_FILE
    run_cmd "cansend $CAN_INTERFACE 123#DEADBEEF"
    sleep 1
    run_cmd "ip -statistics link show $CAN_INTERFACE"
else
    echo "cansend not available" | tee -a $LOG_FILE
fi

echo "=== Diagnostic Complete ===" | tee -a $LOG_FILE
echo "Log saved to: $LOG_FILE" | tee -a $LOG_FILE
echo ""
echo "=== Recommended Next Steps ==="
echo "1. Check hardware connections and termination resistors"
echo "2. Verify STM32F103 CAN configuration matches Linux bitrate"
echo "3. Update kernel if using older version (recommended: 6.1+)"
echo "4. Monitor both sides of communication simultaneously"
echo "5. Consider applying mcp251xfd driver patches if issues persist"