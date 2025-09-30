# Quick Fixes for mcp251xfd CAN Issues

## Immediate Actions (Run These First)

### 1. Check Hardware
```bash
# Verify 120Ω termination resistors at both ends
# Check CANH/CANL connections
# Ensure common ground between boards
# Verify power supply stability
```

### 2. Reset CAN Interface
```bash
sudo ip link set can0 down
sudo ip link set can0 type can bitrate 500000
sudo ip link set can0 up
ip link show can0
```

### 3. Quick Test
```bash
# Terminal 1: Monitor
candump can0 -e

# Terminal 2: Send test frame
cansend can0 123#DEADBEEF
```

### 4. Check for Known Driver Bug
```bash
# Run the 8-frame test
./can_8frame_test.sh can0 15 0.1

# If it stops at frame 8, you have the driver bug
```

## Issue-Specific Fixes

### Problem 1: MCU → Linux (No reception)
**Most likely causes:**
1. **Bitrate mismatch** - Ensure both sides use same bitrate (500kbps recommended)
2. **STM32 not transmitting** - Check STM32 CAN configuration
3. **Hardware issue** - Verify connections and termination

**Quick checks:**
```bash
# Check if interface is receiving anything
candump can0 -e -x

# Monitor error counters
watch -n 1 'cat /sys/class/net/can0/statistics/rx_*'
```

### Problem 2: Linux → MCU (Stops after 8 frames)
**This is a known mcp251xfd driver bug (CVE-2024-41088)**

**Immediate workaround:**
```bash
# Script to reset interface when stuck
#!/bin/bash
while true; do
    sleep 5
    sudo ip link set can0 down
    sleep 1  
    sudo ip link set can0 up
done
```

**Permanent fixes:**
1. Update kernel to 6.1+ with latest patches
2. Apply CVE-2024-41088 patch manually
3. Use different CAN controller

## STM32F103 Quick Checklist

### Essential CAN Configuration
```c
// Ensure these settings match Linux side:
hcan.Init.Prescaler = 18;        // For 500kbps @ 72MHz
hcan.Init.AutoBusOff = ENABLE;   // Auto-recovery
hcan.Init.AutoRetransmission = ENABLE; // Important!

// Check error counters regularly:
CAN_ErrorCountTypeDef errors;
HAL_CAN_GetErrorCounters(&hcan, &errors);
```

### Common STM32 Issues
1. **Wrong bitrate calculation** - Use CAN calculator tools
2. **Missing filter configuration** - Configure at least one filter
3. **No error handling** - Monitor error callbacks
4. **Clock configuration** - Verify system clock frequency

## Diagnostic Commands

### Run Full Diagnostic
```bash
./can_diagnostic.sh can0
```

### Test 8-Frame Bug
```bash
./can_8frame_test.sh can0 20 0.1
```

### Monitor Real-time
```bash
# Watch statistics
watch -n 1 'ip -s link show can0'

# Monitor errors
dmesg -w | grep -i can
```

## Emergency Reset Procedure

If CAN communication completely stops:

```bash
# 1. Stop all CAN processes
sudo killall candump cansend

# 2. Reset interface
sudo ip link set can0 down
sudo modprobe -r mcp251xfd
sleep 2
sudo modprobe mcp251xfd
sudo ip link set can0 type can bitrate 500000
sudo ip link set can0 up

# 3. Test basic functionality
cansend can0 123#DEADBEEF
candump can0 &
```

## When to Use Each Solution

| Symptom | Likely Cause | Quick Fix | Long-term Solution |
|---------|--------------|-----------|-------------------|
| No RX from MCU | Bitrate/HW issue | Check connections | Fix STM32 config |
| Stops at 8 frames | Driver bug | Interface reset | Update kernel |
| Bus-off errors | Electrical issue | Check termination | Fix hardware |
| Random drops | SPI problems | Reduce frame rate | Driver update |

## Success Indicators

✅ **Working system should show:**
- `candump can0` receives frames from STM32
- STM32 receives >20 frames continuously  
- Error counters remain at 0
- No bus-off conditions

## Next Steps If Nothing Works

1. **Try different bitrates**: 250kbps, 125kbps
2. **Use logic analyzer**: Verify electrical signals
3. **Test with known good device**: Isolate problem
4. **Consider hardware replacement**: Different CAN controller
5. **Check kernel version**: `uname -r` (need 6.1+)

Run `./can_diagnostic.sh` for complete system analysis.