#!/bin/bash

# Test script for the "8 frames then stop" issue
# This script helps diagnose the buffer overflow problem

CAN_INTERFACE=${1:-can0}
FRAME_COUNT=${2:-20}
DELAY=${3:-0.1}

echo "=== CAN 8-Frame Issue Test ==="
echo "Interface: $CAN_INTERFACE"
echo "Frames to send: $FRAME_COUNT"
echo "Delay between frames: ${DELAY}s"
echo ""

# Setup interface
echo "Setting up CAN interface..."
sudo ip link set $CAN_INTERFACE down 2>/dev/null
sudo ip link set $CAN_INTERFACE type can bitrate 500000 2>/dev/null
sudo ip link set $CAN_INTERFACE up 2>/dev/null

if [ $? -ne 0 ]; then
    echo "Failed to setup CAN interface. Check permissions and hardware."
    exit 1
fi

# Start monitoring in background
echo "Starting CAN monitor..."
candump $CAN_INTERFACE -t z > /tmp/candump_output.log 2>&1 &
CANDUMP_PID=$!

# Give monitor time to start
sleep 1

echo "Starting transmission test..."
echo "Monitor STM32F103 to see when it stops receiving..."
echo ""

# Send frames with monitoring
for i in $(seq 1 $FRAME_COUNT); do
    # Create unique data for each frame
    DATA=$(printf "%02X%02X%02X%02X%02X%02X%02X%02X" $((i%256)) $((i%256)) $((i%256)) $((i%256)) $((i%256)) $((i%256)) $((i%256)) $((i%256)))
    
    echo -n "Frame $i: "
    if cansend $CAN_INTERFACE 123#$DATA 2>/dev/null; then
        echo "Sent ID:123 Data:$DATA"
    else
        echo "FAILED to send frame $i"
        # Check interface status
        echo "Interface status:"
        ip link show $CAN_INTERFACE
        echo "TX errors: $(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_errors 2>/dev/null)"
        echo "TX dropped: $(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_dropped 2>/dev/null)"
        break
    fi
    
    # Check for errors after each frame
    TX_ERRORS=$(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_errors 2>/dev/null || echo "0")
    TX_DROPPED=$(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_dropped 2>/dev/null || echo "0")
    
    if [ "$TX_ERRORS" != "0" ] || [ "$TX_DROPPED" != "0" ]; then
        echo "  WARNING: TX errors=$TX_ERRORS, dropped=$TX_DROPPED"
    fi
    
    # Special attention around frame 8
    if [ $i -eq 8 ]; then
        echo ""
        echo "*** FRAME 8 SENT - Monitor STM32 closely ***"
        echo "If STM32 stops receiving after this, it confirms the 8-frame bug"
        echo ""
    fi
    
    sleep $DELAY
done

echo ""
echo "Transmission test complete. Waiting 2 seconds for final frames..."
sleep 2

# Stop monitoring
kill $CANDUMP_PID 2>/dev/null
wait $CANDUMP_PID 2>/dev/null

echo ""
echo "=== Test Results ==="
echo "Frames sent: $i"
echo "TX Statistics:"
echo "  Packets: $(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_packets 2>/dev/null)"
echo "  Errors:  $(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_errors 2>/dev/null)"
echo "  Dropped: $(cat /sys/class/net/$CAN_INTERFACE/statistics/tx_dropped 2>/dev/null)"

echo ""
echo "CAN dump output (what was actually transmitted):"
if [ -f /tmp/candump_output.log ]; then
    cat /tmp/candump_output.log
    TRANSMITTED_COUNT=$(grep -c "123#" /tmp/candump_output.log 2>/dev/null || echo "0")
    echo ""
    echo "Frames captured by candump: $TRANSMITTED_COUNT"
else
    echo "No candump output available"
fi

echo ""
echo "=== Analysis ==="
if [ "$TRANSMITTED_COUNT" -lt "$FRAME_COUNT" ]; then
    echo "⚠️  ISSUE DETECTED: Not all frames were transmitted successfully"
    if [ "$TRANSMITTED_COUNT" -eq 8 ] || [ "$TRANSMITTED_COUNT" -eq 7 ]; then
        echo "🔍 This matches the reported 8-frame limit bug!"
        echo ""
        echo "Recommended actions:"
        echo "1. Update mcp251xfd driver (apply CVE-2024-41088 patch)"
        echo "2. Check kernel version (use 6.1+ with latest patches)"
        echo "3. Try reducing transmission rate"
        echo "4. Implement periodic interface reset as workaround"
    fi
else
    echo "✅ All frames transmitted successfully"
    echo "The issue might be on the STM32F103 receiving side"
fi

echo ""
echo "=== Workaround Test ==="
echo "Testing interface reset workaround..."
sudo ip link set $CAN_INTERFACE down
sleep 1
sudo ip link set $CAN_INTERFACE up
echo "Interface reset complete. Try sending frames again."

# Cleanup
rm -f /tmp/candump_output.log