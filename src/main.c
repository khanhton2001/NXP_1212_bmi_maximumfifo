/*
*   Copyright 2020-2021 NXP
*
*   NXP Confidential. This software is owned or controlled by NXP and may only be used strictly
*   in accordance with the applicable license terms.  By expressly accepting
*   such terms or by downloading, installing, activating and/or otherwise using
*   the software, you are agreeing that you have read, and that you agree to
*   comply with and are bound by, such license terms.  If you do not agree to
*   be bound by the applicable license terms, then you may not retain,
*   install, activate or otherwise use the software.
*
*   This file contains sample code only. It is not part of the production code deliverables.
*/

#ifdef __cplusplus
extern "C" {
#endif


/*==================================================================================================
*                                        INCLUDE FILES
* 1) system and project includes
* 2) needed interfaces from external units
* 3) internal and external interfaces from this unit
==================================================================================================*/
#include "Mcu.h"
#include "Mcal.h"
#include "Platform.h"
#include "Port.h"
#include "CDD_I2c.h"
#include "CDD_Mcl.h"
#include "check_example.h"


#include "bmi2.h"
#include "bmi270.h"
#include <string.h> /* for memset */
#include <stdio.h>  /* for printf */
#include <stdint.h>

/*==================================================================================================
*                          LOCAL TYPEDEFS (STRUCTURES, UNIONS, ENUMS)
==================================================================================================*/

/*==================================================================================================
*                                       LOCAL MACROS
==================================================================================================*/

#define TRANSFER_SIZE 8U

/*==================================================================================================
*                                      LOCAL CONSTANTS
==================================================================================================*/

/*==================================================================================================
*                                      LOCAL VARIABLES
==================================================================================================*/

/*==================================================================================================
*                                      GLOBAL CONSTANTS
==================================================================================================*/

/*==================================================================================================
*                                      GLOBAL VARIABLES
==================================================================================================*/

#define I2C_START_SEC_VAR_INIT_UNSPECIFIED
#include "I2c_MemMap.h"

/* Master buffer to receive data */
I2c_DataType rxBufferSlave[TRANSFER_SIZE] = {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0};
/* Slave buffer to receive data */
I2c_DataType rxBufferMaster[TRANSFER_SIZE] = {0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0, 0x0};
/* Data to be transmitted, used by both slave and master */
I2c_DataType txBuffer[TRANSFER_SIZE] = {0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7};

#define I2C_STOP_SEC_VAR_INIT_UNSPECIFIED
#include "I2c_MemMap.h"

/* Array of I2C requests. One request to receive data and one request to send data */
I2c_RequestType pRequest[2] =
{
    /* Slave address */ /*10 bit address*/ /* expect Nack */ /*repeated start */ /*buffer size */ /*Data direction */ /*Buffer*/
{   0x32,               FALSE,             FALSE,            FALSE,              8U,              I2C_SEND_DATA,      txBuffer},
{   0x32,               FALSE,             FALSE,            FALSE,              8U,              I2C_RECEIVE_DATA,   rxBufferMaster}

};

/*==================================================================================================
*                                   LOCAL FUNCTION PROTOTYPES
==================================================================================================*/

/*==================================================================================================
*                                       LOCAL FUNCTIONS
==================================================================================================*/

/*==================================================================================================
*                                       GLOBAL FUNCTIONS
==================================================================================================*/

/* ====== Configuration macros - change if necessary ====== */
#define I2C_HW_UNIT         0U          /* I2C channel / hardware instance to use */
#define BMI270_I2C_ADDR     ((I2c_AddressType)0x68U) /* 7-bit address (0x68 or 0x69) */
#define BMI_I2C_BUF_SZ      32U

/* Forward declarations of port functions used by Bosch API */
static int8_t bmi2_port_read(uint8_t reg_addr, uint8_t *data, uint16_t len);
static int8_t bmi2_port_write(uint8_t reg_addr, const uint8_t *data, uint16_t len);
static void   bmi_delay_us_busy(uint32_t period_us);

/* Helper: write register pointer (1 byte) with repeated start - blocking */
static int8_t bmi2_write_reg_ptr(uint8_t reg)
{
    I2c_RequestType req = {0};
    req.SlaveAddress = BMI270_I2C_ADDR;
    req.BitsSlaveAddressSize = FALSE;      /* 7-bit address */
    req.ExpectNack = FALSE;
    req.RepeatedStart = TRUE;              /* keep bus for repeated start */
    req.BufferSize = 1U;
    req.DataDirection = I2C_SEND_DATA;
    req.DataBuffer = (I2c_DataType *)&reg;

    /* Blocking transmit */
    (void)I2c_SyncTransmit(I2C_HW_UNIT, &req);

    /* Wait until finished */
    while ((I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_SEND) ||
           (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_RECEIVE))
    {
        /* busy wait */
    }

    if (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_FINISHED)
        return (int8_t)BMI2_OK;
    else
        return (int8_t)BMI2_E_COM_FAIL;
}

/* Implementation of read for Bosch API:
 * Reads 'len' bytes starting at register reg_addr into data[].
 * Uses "write reg pointer" then read pattern using I2c_SyncTransmit.
 */
static int8_t bmi2_port_read(uint8_t reg_addr, uint8_t *data, uint16_t len)
{
    I2c_RequestType req = {0};

    if (len == 0 || data == NULL) return (int8_t)BMI2_E_INVALID_INPUT;

    /* 1) send register pointer with repeated start */
    if (bmi2_write_reg_ptr(reg_addr) != BMI2_OK)
    {
        return (int8_t)BMI2_E_COM_FAIL;
    }

    /* 2) read len bytes */
    req.SlaveAddress = BMI270_I2C_ADDR;
    req.BitsSlaveAddressSize = FALSE;
    req.ExpectNack = FALSE;
    req.RepeatedStart = FALSE; /* will generate STOP at end */
    req.BufferSize = (uint16)len;
    req.DataDirection = I2C_RECEIVE_DATA;
    req.DataBuffer = (I2c_DataType *)data;

    (void)I2c_SyncTransmit(I2C_HW_UNIT, &req);
    while ((I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_SEND) ||
           (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_RECEIVE))
    {
        /* busy wait */
    }

    if (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_FINISHED)
        return (int8_t)BMI2_OK;
    else
        return (int8_t)BMI2_E_COM_FAIL;
}

/* Implementation of write for Bosch API:
 * Writes len bytes to reg_addr (sends [reg_addr, data0, data1, ...])
 */
static int8_t bmi2_port_write(uint8_t reg_addr, const uint8_t *data, uint16_t len)
{
    I2c_RequestType req = {0};
    uint8_t buf[BMI_I2C_BUF_SZ];
    uint16_t i;

    if (data == NULL || len == 0 || (len + 1U) > sizeof(buf))
        return (int8_t)BMI2_E_INVALID_INPUT;

    buf[0] = reg_addr;
    for (i = 0; i < len; ++i) buf[i + 1] = data[i];

    req.SlaveAddress = BMI270_I2C_ADDR;
    req.BitsSlaveAddressSize = FALSE;
    req.ExpectNack = FALSE;
    req.RepeatedStart = FALSE;
    req.BufferSize = (uint16)(len + 1U);
    req.DataDirection = I2C_SEND_DATA;
    req.DataBuffer = (I2c_DataType *)buf;

    (void)I2c_SyncTransmit(I2C_HW_UNIT, &req);
    while ((I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_SEND) ||
           (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_RECEIVE))
    {
        /* busy wait */
    }

    if (I2c_GetStatus(I2C_HW_UNIT) == I2C_CH_FINISHED)
        return (int8_t)BMI2_OK;
    else
        return (int8_t)BMI2_E_COM_FAIL;
}

/* Busy-wait microsecond delay.
 * This avoids using OSIF_TimeDelay or other platform-specific delay APIs.
 * NOTE: calibration factor is rough and depends on CPU speed. For initialization
 * waits the accuracy is not critical; if precise delays required, replace with OS timer.
 */
static void bmi_delay_us_busy(uint32_t period_us)
{
    volatile uint32_t loops = period_us * 12U; /* tuned for ~12 cycles per us @ default clock - adjust if needed */
    while (loops--) { __asm("nop"); }
}



/**
 * I2c_Callback is called for all I2C events such as data transmission,
 * reception, and error handling.
 */
void I2c_Callback(uint8 u8Event, uint8 u8Channel)
{
    switch(u8Event)
    {
        case I2C_EVENT_RX_REQ_SLAVE:
            /* Process slave receive request */
            /* Set the slave buffer to be used to store the data received from master */
            I2c_PrepareSlaveBuffer(u8Channel, TRANSFER_SIZE, rxBufferSlave);
            break;

        case I2C_EVENT_TX_REQ_SLAVE:
            /* Process slave transmit request */
            /* Set the slave buffer with the data to be transmitted to master */
            I2c_PrepareSlaveBuffer(u8Channel, TRANSFER_SIZE, txBuffer);
            break;

        default:
            (void) u8Channel;
    }
}

int main(void)
{
    uint32 timeout = 0xFFFF;
    boolean checkOk = TRUE;
    uint8 i;
    I2c_StatusType status;
    struct bmi2_dev bmi;
      struct bmi2_sensor_data sensor_data;
      struct bmi2_sens_config cfg[2];
      uint8_t sensor_list[2] = { BMI2_ACCEL, BMI2_GYRO };
      int8_t rslt;



    /* Init system clock */
#if (MCU_PRECOMPILE_SUPPORT == STD_ON)
    Mcu_Init(NULL_PTR);
#elif (MCU_PRECOMPILE_SUPPORT == STD_OFF)
    Mcu_Init(&Mcu_Config_VS_0);
#endif

    /* Initialize the clock tree and apply PLL as system clock */
    Mcu_InitClock(McuClockSettingConfig_0);
#if (MCU_NO_PLL == STD_OFF)
    while ( MCU_PLL_LOCKED != Mcu_GetPllStatus() )
    {
      /* Busy wait until the System PLL is locked */
    }
    /* Activate the PLL clock to the MCU clock distribution */
    Mcu_DistributePllClock();
#endif
    /* Activate MCU power mode from McuModeSettingConf_0 */
    Mcu_SetMode(McuModeSettingConf_0);

    /* Init Pins for Flexio and LPI2C */
    Port_Init(NULL_PTR);
    /* Enable LPI2C interrupts and install interrupt handlers */
    Platform_Init(NULL_PTR);

    /* Initialize Mcl driver to use FlexIO channels */
#if (MCL_PRECOMPILE_SUPPORT == STD_ON)
    Mcl_Init(NULL_PTR);
#elif (MCL_PRECOMPILE_SUPPORT == STD_OFF)
    Mcl_Init(&Mcl_Config_VS_0);
#endif

    /*
     * Set up the I2C peripheral with the specified configuration parameters.
     * It configures the I2C clock speed, address mode, and other relevant settings
     * to prepare the I2C module for communication.
     */
#if (I2C_PRECOMPILE_SUPPORT == STD_ON)
    I2c_Init(NULL_PTR);
#elif (I2C_PRECOMPILE_SUPPORT == STD_OFF)
    I2c_Init(&I2c_Config_VS_0);
#endif

    /* Make slave channel available to process a request */
    /* Small pause for hardware stable (use busy delay) */
        bmi_delay_us_busy(1000U * 10U); /* 10 ms */

        /* ======== Set up bmi2_dev hooks ======== */
        memset(&bmi, 0, sizeof(bmi));
        bmi.intf = BMI2_I2C_INTF;
        /* The function pointer types in bmi2_dev vary by API version.
           Here we assign compatible functions (read/write signatures used by common SensorAPI).
           If your bmi2.h uses different prototypes (with intf_ptr), adapt accordingly. */
        bmi.read = (int8_t (*)(uint8_t, uint8_t*, uint16_t))bmi2_port_read;
        bmi.write = (int8_t (*)(uint8_t, const uint8_t*, uint16_t))bmi2_port_write;
        bmi.delay_us = (void (*)(uint32_t))bmi_delay_us_busy;
        bmi.read_write_len = 32U;

        /* Initialize BMI270 (this performs required chip init) */
        rslt = bmi270_init(&bmi);
        if (rslt != BMI2_OK)
        {
        //    PRINTF("BMI270 init failed! rslt=%d\r\n", (int)rslt);
            /* Optionally stop here or continue trying */
            for(;;) { /* halt */ }
        }
        else
        {
       //     PRINTF("BMI270 init OK\r\n");
        }

        /* Configure accelerometer */
        cfg[0].type = BMI2_ACCEL;
        cfg[0].cfg.acc.odr = BMI2_ACC_ODR_200HZ;
        cfg[0].cfg.acc.range = BMI2_ACC_RANGE_4G;
        cfg[0].cfg.acc.bwp = BMI2_ACC_OSR4_AVG1;
        cfg[0].cfg.acc.filter_perf = BMI2_PERF_OPT_MODE;

        /* Configure gyroscope */
        cfg[1].type = BMI2_GYRO;
        cfg[1].cfg.gyr.odr = BMI2_GYR_ODR_200HZ;
        cfg[1].cfg.gyr.range = BMI2_GYR_RANGE_500;
        cfg[1].cfg.gyr.bwp = BMI2_GYR_OSR4_MODE;
        cfg[1].cfg.gyr.noise_perf = BMI2_PERF_OPT_MODE;

        rslt = bmi2_set_sensor_config(cfg, 2, &bmi);
        if (rslt != BMI2_OK)
        {
     //       PRINTF("bmi2_set_sensor_config failed: %d\r\n", (int)rslt);
            /* continue anyway or handle error */
        }

        /* Enable accel + gyro sensors */
        rslt = bmi2_sensor_enable(sensor_list, 2, &bmi);
        if (rslt != BMI2_OK)
        {
        //    PRINTF("bmi2_sensor_enable failed: %d\r\n", (int)rslt);
        }
        else
        {
          //  PRINTF("Sensors enabled\r\n");
        }

        /* Optionally wait a bit for ODR to stabilize */
        bmi_delay_us_busy(1000U * 5U); /* 5 ms */

        /* ===== Main loop: read 6 values and print ===== */


        /* unreachable */
        return 0;
    }

#ifdef __cplusplus
}
#endif

/** @} */
