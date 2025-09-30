/*
 * STM32F103 CAN Configuration Reference
 * Use this as a reference for proper CAN setup on STM32F103
 */

#include "stm32f1xx_hal.h"

CAN_HandleTypeDef hcan;

/*
 * CAN GPIO Configuration for STM32F103
 * PA11 (CAN_RX) and PA12 (CAN_TX) - Default pins
 * Alternative: PB8 (CAN_RX) and PB9 (CAN_TX) - Remapped pins
 */
void CAN_GPIO_Config(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    
    /* Enable GPIO clocks */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_CAN1_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();
    
    /* Configure CAN pins: PA11 (RX) and PA12 (TX) */
    GPIO_InitStruct.Pin = GPIO_PIN_11;          // CAN_RX
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    
    GPIO_InitStruct.Pin = GPIO_PIN_12;          // CAN_TX
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

/*
 * CAN Bitrate Configuration for STM32F103
 * This configuration assumes 72MHz system clock
 * Adjust Prescaler based on your system clock frequency
 */
HAL_StatusTypeDef CAN_Config(uint32_t bitrate) {
    CAN_FilterTypeDef sFilterConfig;
    
    hcan.Instance = CAN1;
    hcan.Init.TimeTriggeredMode = DISABLE;
    hcan.Init.AutoBusOff = ENABLE;           // Important: Auto-recovery from bus-off
    hcan.Init.AutoWakeUp = DISABLE;
    hcan.Init.AutoRetransmission = ENABLE;   // Important: Enable retransmission
    hcan.Init.ReceiveFifoLocked = DISABLE;
    hcan.Init.TransmitFifoPriority = DISABLE;
    hcan.Init.Mode = CAN_MODE_NORMAL;
    hcan.Init.SyncJumpWidth = CAN_SJW_1TQ;
    
    /* Bitrate calculation for 72MHz system clock */
    switch(bitrate) {
        case 1000000:  // 1 Mbps
            hcan.Init.Prescaler = 9;
            hcan.Init.TimeSeg1 = CAN_BS1_6TQ;
            hcan.Init.TimeSeg2 = CAN_BS2_1TQ;
            break;
        case 500000:   // 500 kbps - Most common
            hcan.Init.Prescaler = 18;
            hcan.Init.TimeSeg1 = CAN_BS1_6TQ;
            hcan.Init.TimeSeg2 = CAN_BS2_1TQ;
            break;
        case 250000:   // 250 kbps
            hcan.Init.Prescaler = 36;
            hcan.Init.TimeSeg1 = CAN_BS1_6TQ;
            hcan.Init.TimeSeg2 = CAN_BS2_1TQ;
            break;
        case 125000:   // 125 kbps
            hcan.Init.Prescaler = 72;
            hcan.Init.TimeSeg1 = CAN_BS1_6TQ;
            hcan.Init.TimeSeg2 = CAN_BS2_1TQ;
            break;
        default:
            return HAL_ERROR;
    }
    
    if (HAL_CAN_Init(&hcan) != HAL_OK) {
        return HAL_ERROR;
    }
    
    /* Configure CAN filter to accept all messages */
    sFilterConfig.FilterBank = 0;
    sFilterConfig.FilterMode = CAN_FILTERMODE_IDMASK;
    sFilterConfig.FilterScale = CAN_FILTERSCALE_32BIT;
    sFilterConfig.FilterIdHigh = 0x0000;
    sFilterConfig.FilterIdLow = 0x0000;
    sFilterConfig.FilterMaskIdHigh = 0x0000;
    sFilterConfig.FilterMaskIdLow = 0x0000;
    sFilterConfig.FilterFIFOAssignment = CAN_RX_FIFO0;
    sFilterConfig.FilterActivation = ENABLE;
    sFilterConfig.SlaveStartFilterBank = 14;
    
    if (HAL_CAN_ConfigFilter(&hcan, &sFilterConfig) != HAL_OK) {
        return HAL_ERROR;
    }
    
    /* Start CAN peripheral */
    if (HAL_CAN_Start(&hcan) != HAL_OK) {
        return HAL_ERROR;
    }
    
    /* Activate CAN notifications */
    if (HAL_CAN_ActivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING) != HAL_OK) {
        return HAL_ERROR;
    }
    
    return HAL_OK;
}

/*
 * CAN Transmission Function
 * Returns transmission status for debugging
 */
HAL_StatusTypeDef CAN_Transmit(uint32_t id, uint8_t* data, uint8_t length) {
    CAN_TxHeaderTypeDef TxHeader;
    uint32_t TxMailbox;
    
    TxHeader.StdId = id;
    TxHeader.ExtId = 0;
    TxHeader.RTR = CAN_RTR_DATA;
    TxHeader.IDE = CAN_ID_STD;
    TxHeader.DLC = length;
    TxHeader.TransmitGlobalTime = DISABLE;
    
    HAL_StatusTypeDef status = HAL_CAN_AddTxMessage(&hcan, &TxHeader, data, &TxMailbox);
    
    if (status == HAL_OK) {
        /* Wait for transmission to complete */
        uint32_t timeout = 1000; // 1 second timeout
        while (HAL_CAN_IsTxMessagePending(&hcan, TxMailbox) && timeout > 0) {
            HAL_Delay(1);
            timeout--;
        }
        
        if (timeout == 0) {
            return HAL_TIMEOUT;
        }
    }
    
    return status;
}

/*
 * CAN Reception Callback
 * This function is called when a CAN message is received
 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan) {
    CAN_RxHeaderTypeDef RxHeader;
    uint8_t RxData[8];
    
    if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &RxHeader, RxData) == HAL_OK) {
        /* Process received message */
        /* Add your message processing code here */
        
        /* Example: Echo received data back */
        // CAN_Transmit(RxHeader.StdId + 1, RxData, RxHeader.DLC);
    }
}

/*
 * CAN Error Callback
 * Monitor this for bus errors
 */
void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *hcan) {
    uint32_t error = HAL_CAN_GetError(hcan);
    
    /* Log error for debugging */
    if (error & HAL_CAN_ERROR_EWG) {
        // Error warning flag
    }
    if (error & HAL_CAN_ERROR_EPV) {
        // Error passive flag
    }
    if (error & HAL_CAN_ERROR_BOF) {
        // Bus-off flag - Critical error
        // May need to restart CAN peripheral
    }
    if (error & HAL_CAN_ERROR_STF) {
        // Stuff error
    }
    if (error & HAL_CAN_ERROR_FOR) {
        // Form error
    }
    if (error & HAL_CAN_ERROR_ACK) {
        // Acknowledgment error - No other node on bus?
    }
    if (error & HAL_CAN_ERROR_BR) {
        // Bit recessive error
    }
    if (error & HAL_CAN_ERROR_BD) {
        // Bit dominant error
    }
    if (error & HAL_CAN_ERROR_CRC) {
        // CRC error
    }
}

/*
 * Test function to verify CAN communication
 * Call this periodically to test communication with mcp251xfd
 */
void CAN_Communication_Test(void) {
    static uint32_t counter = 0;
    uint8_t test_data[8];
    
    /* Prepare test data */
    test_data[0] = 0xDE;
    test_data[1] = 0xAD;
    test_data[2] = 0xBE;
    test_data[3] = 0xEF;
    test_data[4] = (counter >> 24) & 0xFF;
    test_data[5] = (counter >> 16) & 0xFF;
    test_data[6] = (counter >> 8) & 0xFF;
    test_data[7] = counter & 0xFF;
    
    /* Send test message */
    HAL_StatusTypeDef status = CAN_Transmit(0x123, test_data, 8);
    
    if (status != HAL_OK) {
        /* Handle transmission error */
        /* Check CAN error status */
        uint32_t error = HAL_CAN_GetError(&hcan);
        // Log error or take corrective action
    }
    
    counter++;
}

/*
 * Diagnostic function to check CAN status
 */
void CAN_Diagnostics(void) {
    /* Check CAN state */
    HAL_CAN_StateTypeDef state = HAL_CAN_GetState(&hcan);
    
    /* Get error counters */
    CAN_ErrorCountTypeDef error_counters;
    HAL_CAN_GetErrorCounters(&hcan, &error_counters);
    
    /* Log diagnostic information */
    // printf("CAN State: %d\n", state);
    // printf("TX Error Counter: %d\n", error_counters.TxErrorCnt);
    // printf("RX Error Counter: %d\n", error_counters.RxErrorCnt);
    
    /* Check for bus-off condition */
    if (error_counters.TxErrorCnt > 255) {
        /* Bus-off condition - restart CAN */
        HAL_CAN_Stop(&hcan);
        HAL_Delay(100);
        HAL_CAN_Start(&hcan);
    }
}

/*
 * Main initialization function
 * Call this from your main() function
 */
void CAN_System_Init(void) {
    /* Initialize GPIO */
    CAN_GPIO_Config();
    
    /* Initialize CAN with 500kbps - match Linux side */
    if (CAN_Config(500000) != HAL_OK) {
        /* Initialization error - handle appropriately */
        while(1); // Or call Error_Handler()
    }
    
    /* System is ready for CAN communication */
}