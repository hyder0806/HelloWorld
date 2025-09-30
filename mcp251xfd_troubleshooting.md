# MCP251XFD CAN Driver Troubleshooting Guide

## Issue Summary
- **Hardware**: Linux board with mcp251xfd chip + STM32F103 MCU
- **Protocol**: Classical CAN 2.0 frames
- **Problems**:
  1. MCU → mcp251xfd: No data received (`candump can0` shows nothing)
  2. mcp251xfd → MCU: Only first 8 CAN frames received, then communication stops

## Root Cause Analysis

### Known Driver Issues
The mcp251xfd driver has several documented issues that match your symptoms:

1. **CVE-2024-41088**: Infinite loop during transmission failures
2. **Buffer overflow issues**: Can cause communication to stop after several frames
3. **SPI communication problems**: Can lead to dropped frames

## Step-by-Step Troubleshooting

### 1. Hardware Verification

#### Check CAN Bus Wiring
```bash
# Verify physical connections:
# - CANH and CANL connected between boards
# - Termination resistors (120Ω) at both ends
# - Proper ground connection
# - Power supply stability
```

#### Verify SPI Interface (for mcp251xfd)
```bash
# Check SPI bus integrity
dmesg | grep -i spi
# Look for SPI errors or conflicts
```

### 2. Driver and Kernel Checks

#### Check mcp251xfd Driver Status
```bash
# Check if driver is loaded
lsmod | grep mcp251xfd

# Check kernel messages for CAN errors
dmesg | grep -i can
dmesg | grep -i mcp251xfd

# Check for recent driver errors
journalctl -f | grep can
```

#### Verify Kernel Version
```bash
uname -r
# Ensure you're running a recent kernel with mcp251xfd fixes
# Recommended: Linux 6.1+ with latest patches
```

### 3. CAN Interface Configuration

#### Configure CAN Interface
```bash
# Bring down interface first
sudo ip link set can0 down

# Configure bitrate (adjust to match your setup)
sudo ip link set can0 type can bitrate 500000

# Bring interface up
sudo ip link set can0 up

# Check interface status
ip link show can0
```

#### Check CAN Statistics
```bash
# View CAN interface statistics
cat /proc/net/can/stats
ip -details -statistics link show can0
```

### 4. Debug Communication Issues

#### Issue 1: MCU → mcp251xfd (No Reception)

**Debugging Steps:**
```bash
# Monitor CAN bus for any activity
candump can0 -e

# Check for error frames
candump can0 -e -x

# Verify interface is receiving anything
cansniffer can0

# Check receive error counters
cat /sys/class/net/can0/statistics/rx_errors
```

**Common Causes:**
- Bitrate mismatch between MCU and Linux board
- Incorrect CAN frame format (Standard vs Extended ID)
- Hardware connection issues
- MCU CAN peripheral not transmitting

**STM32F103 MCU Side Checks:**
```c
// Verify STM32 CAN configuration
// 1. Check if CAN peripheral is enabled
// 2. Verify bitrate calculation
// 3. Confirm transmission success
// 4. Check for bus-off state
```

#### Issue 2: mcp251xfd → MCU (Stops after 8 frames)

**This is a classic buffer overflow or driver bug symptom.**

**Debugging Steps:**
```bash
# Monitor transmission with detailed stats
candump can0 -t z &
for i in {1..20}; do
  cansend can0 123#DEADBEEF
  sleep 0.1
done

# Check TX buffer status
cat /sys/class/net/can0/statistics/tx_dropped
cat /sys/class/net/can0/statistics/tx_errors

# Monitor driver internals
echo 1 > /proc/sys/net/core/netdev_budget_usecs
```

**Known Solutions:**

1. **Apply Latest Driver Patches:**
```bash
# Update to latest kernel or apply these patches:
# - "can: mcp251xfd: fix infinite loop when xmit fails"
# - Fix for CVE-2024-41088
```

2. **Adjust TX Buffer Size:**
```bash
# Some distributions allow TX buffer tuning
ethtool -G can0 tx 32 2>/dev/null || echo "ethtool not supported"
```

3. **Reset Interface After Each Session:**
```bash
# Script to reset interface when issues occur
#!/bin/bash
sudo ip link set can0 down
sleep 1
sudo ip link set can0 up
```

### 5. Advanced Debugging

#### Enable Driver Debug Messages
```bash
# Enable CAN debug messages
echo 'module mcp251xfd +p' > /sys/kernel/debug/dynamic_debug/control
echo 'module can_dev +p' > /sys/kernel/debug/dynamic_debug/control

# Monitor debug output
dmesg -w | grep -i can
```

#### SPI Bus Analysis
```bash
# Check SPI configuration
cat /sys/kernel/debug/spi/spi*/spi*
# Look for speed, mode, and error statistics
```

#### Test with Different Frame Types
```bash
# Test with different CAN frame formats
cansend can0 123#11223344        # Standard frame
cansend can0 12345678#11223344   # Extended frame

# Test with different data lengths
for i in {1..8}; do
  cansend can0 123#$(printf '%02x' $(seq 1 $i) | tr -d '\n')
done
```

### 6. Workarounds and Solutions

#### Immediate Workarounds

1. **Periodic Interface Reset:**
```bash
# Add to cron or systemd timer
*/5 * * * * /usr/local/bin/can_reset.sh
```

2. **Reduce Frame Rate:**
```bash
# Add delays between transmissions
cansend can0 123#11223344
sleep 0.01
```

3. **Use Socket CAN Filters:**
```python
import can

bus = can.interface.Bus(channel='can0', bustype='socketcan')
# Implement proper message handling with acknowledgments
```

#### Long-term Solutions

1. **Update Kernel:**
   - Upgrade to Linux 6.1+ with latest mcp251xfd patches
   - Or apply specific patches manually

2. **Driver Parameters:**
```bash
# Add to /etc/modprobe.d/can.conf
options mcp251xfd clock_freq=20000000
options can_dev debug=1
```

3. **Hardware Alternatives:**
   - Consider using different CAN controller if issues persist
   - Verify SPI clock speed compatibility

### 7. Testing Procedures

#### Basic Communication Test
```bash
#!/bin/bash
# Test script for CAN communication

# Setup
sudo ip link set can0 down
sudo ip link set can0 type can bitrate 500000
sudo ip link set can0 up

# Start monitoring
candump can0 &
CANDUMP_PID=$!

# Test transmission
echo "Testing CAN transmission..."
for i in {1..20}; do
  echo "Sending frame $i"
  cansend can0 123#DEADBEEF$i
  sleep 0.5
done

# Cleanup
kill $CANDUMP_PID
```

#### STM32F103 Test Code
```c
// Basic CAN test for STM32F103
#include "stm32f1xx_hal.h"

CAN_HandleTypeDef hcan;

void CAN_Config(void) {
    hcan.Instance = CAN1;
    hcan.Init.Prescaler = 18;  // Adjust for your clock
    hcan.Init.Mode = CAN_MODE_NORMAL;
    hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
    hcan.Init.TimeSeg1 = CAN_BS1_8TQ;
    hcan.Init.TimeSeg2 = CAN_BS2_7TQ;
    hcan.Init.TimeTriggeredMode = DISABLE;
    hcan.Init.AutoBusOff = ENABLE;
    hcan.Init.AutoWakeUp = DISABLE;
    hcan.Init.AutoRetransmission = ENABLE;
    hcan.Init.ReceiveFifoLocked = DISABLE;
    hcan.Init.TransmitFifoPriority = DISABLE;
    
    if (HAL_CAN_Init(&hcan) != HAL_OK) {
        Error_Handler();
    }
    
    HAL_CAN_Start(&hcan);
}

void CAN_Send_Test(void) {
    CAN_TxHeaderTypeDef TxHeader;
    uint8_t TxData[8] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04};
    uint32_t TxMailbox;
    
    TxHeader.StdId = 0x123;
    TxHeader.ExtId = 0;
    TxHeader.RTR = CAN_RTR_DATA;
    TxHeader.IDE = CAN_ID_STD;
    TxHeader.DLC = 8;
    TxHeader.TransmitGlobalTime = DISABLE;
    
    if (HAL_CAN_AddTxMessage(&hcan, &TxHeader, TxData, &TxMailbox) != HAL_OK) {
        // Handle error
    }
}
```

## Next Steps

1. **Start with hardware verification** - ensure proper wiring and termination
2. **Check and update kernel/driver** - ensure you have latest mcp251xfd fixes
3. **Test with reduced frame rate** - confirm basic communication works
4. **Apply workarounds** - implement periodic resets if needed
5. **Consider hardware alternatives** - if driver issues persist

## Common Error Patterns

- **"No frames received"**: Usually hardware/configuration issue
- **"Stops after N frames"**: Typically driver buffer overflow
- **"Bus-off state"**: Often indicates electrical/termination problems
- **"SPI errors"**: Check SPI bus integrity and speed

## Additional Resources

- Linux CAN documentation: `/usr/src/linux/Documentation/networking/can.rst`
- SocketCAN utilities: `can-utils` package
- STM32 CAN examples: STM32CubeF1 package