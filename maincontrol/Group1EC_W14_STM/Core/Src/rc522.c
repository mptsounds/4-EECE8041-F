#include "rc522.h"

/* Registers (minimal set) */
#define CommandReg       0x01
#define ComIrqReg        0x04
#define ErrorReg         0x06
#define FIFODataReg      0x09
#define FIFOLevelReg     0x0A
#define ControlReg       0x0C
#define BitFramingReg    0x0D
#define ModeReg          0x11
#define TxControlReg     0x14
#define TxASKReg         0x15
#define TModeReg         0x2A
#define TPrescalerReg    0x2B
#define TReloadRegH      0x2C
#define TReloadRegL      0x2D

/* PCD Commands */
#define PCD_IDLE         0x00
#define PCD_TRANSCEIVE   0x0C
#define PCD_RESETPHASE   0x0F

/* PICC Commands */
#define PICC_REQA        0x26
#define PICC_ANTICOLL    0x93

static void CS_LOW(RC522_Handle_t *dev)  { HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_RESET); }
static void CS_HIGH(RC522_Handle_t *dev) { HAL_GPIO_WritePin(dev->cs_port, dev->cs_pin, GPIO_PIN_SET);   }

static void RC522_WriteReg(RC522_Handle_t *dev, uint8_t reg, uint8_t val)
{
    uint8_t addr = (reg << 1) & 0x7E; /* write address */
    uint8_t data[2] = { addr, val };

    CS_LOW(dev);
    HAL_SPI_Transmit(dev->hspi, data, 2, HAL_MAX_DELAY);
    CS_HIGH(dev);
}

static uint8_t RC522_ReadReg(RC522_Handle_t *dev, uint8_t reg)
{
    uint8_t addr = ((reg << 1) & 0x7E) | 0x80; /* read address */
    uint8_t tx[2] = { addr, 0x00 };
    uint8_t rx[2] = { 0 };

    CS_LOW(dev);
    HAL_SPI_TransmitReceive(dev->hspi, tx, rx, 2, HAL_MAX_DELAY);
    CS_HIGH(dev);

    return rx[1];
}

static void RC522_SetBitMask(RC522_Handle_t *dev, uint8_t reg, uint8_t mask)
{
    uint8_t tmp = RC522_ReadReg(dev, reg);
    RC522_WriteReg(dev, reg, tmp | mask);
}

static void RC522_ClearBitMask(RC522_Handle_t *dev, uint8_t reg, uint8_t mask)
{
    uint8_t tmp = RC522_ReadReg(dev, reg);
    RC522_WriteReg(dev, reg, tmp & (~mask));
}

static void RC522_Reset(RC522_Handle_t *dev)
{
    /* Hardware reset pulse */
    HAL_GPIO_WritePin(dev->rst_port, dev->rst_pin, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(dev->rst_port, dev->rst_pin, GPIO_PIN_SET);
    HAL_Delay(50);

    /* Soft reset */
    RC522_WriteReg(dev, CommandReg, PCD_RESETPHASE);
    HAL_Delay(50);
}

static void RC522_AntennaOn(RC522_Handle_t *dev)
{
    uint8_t val = RC522_ReadReg(dev, TxControlReg);
    if ((val & 0x03) != 0x03)
        RC522_SetBitMask(dev, TxControlReg, 0x03);
}

/* Minimal transceive */
static uint8_t RC522_Transceive(RC522_Handle_t *dev,
                                uint8_t *send, uint8_t send_len,
                                uint8_t *back,  uint8_t *back_len,
                                uint8_t *valid_bits)
{
    uint8_t irqWait = 0x30; /* RxIRq + IdleIRq */

    RC522_WriteReg(dev, CommandReg, PCD_IDLE);
    RC522_WriteReg(dev, ComIrqReg, 0x7F);     /* clear IRQ flags */
    RC522_WriteReg(dev, FIFOLevelReg, 0x80);  /* flush FIFO */

    for (uint8_t i = 0; i < send_len; i++)
        RC522_WriteReg(dev, FIFODataReg, send[i]);

    RC522_WriteReg(dev, CommandReg, PCD_TRANSCEIVE);
    RC522_SetBitMask(dev, BitFramingReg, 0x80); /* StartSend */

    uint32_t start = HAL_GetTick();
    while (1)
    {
        uint8_t irq = RC522_ReadReg(dev, ComIrqReg);
        if (irq & irqWait) break;
        if (irq & 0x01) return 0; /* timer IRQ -> timeout */
        if ((HAL_GetTick() - start) > 50) return 0; /* safety timeout */
    }

    RC522_ClearBitMask(dev, BitFramingReg, 0x80);

    /* Error check */
    if (RC522_ReadReg(dev, ErrorReg) & 0x13) return 0;

    uint8_t fifoLevel = RC522_ReadReg(dev, FIFOLevelReg);
    uint8_t ctrl = RC522_ReadReg(dev, ControlReg);
    if (valid_bits) *valid_bits = ctrl & 0x07;

    if (fifoLevel > *back_len) return 0;
    *back_len = fifoLevel;

    for (uint8_t i = 0; i < fifoLevel; i++)
        back[i] = RC522_ReadReg(dev, FIFODataReg);

    return 1;
}

/* ---------------- Public API ---------------- */

void RC522_Init(RC522_Handle_t *dev)
{
    CS_HIGH(dev);

    RC522_Reset(dev);

    /* Stable timer defaults used by common init sequences */
    RC522_WriteReg(dev, TModeReg, 0x8D);
    RC522_WriteReg(dev, TPrescalerReg, 0x3E);
    RC522_WriteReg(dev, TReloadRegL, 30);
    RC522_WriteReg(dev, TReloadRegH, 0);

    RC522_WriteReg(dev, TxASKReg, 0x40);
    RC522_WriteReg(dev, ModeReg, 0x3D);

    RC522_AntennaOn(dev);
}

uint8_t RC522_IsCardPresent(RC522_Handle_t *dev)
{
    uint8_t reqa[1] = { PICC_REQA };
    uint8_t back[10] = {0};
    uint8_t back_len = sizeof(back);
    uint8_t valid_bits = 0;

    /* REQA uses 7 bits */
    RC522_WriteReg(dev, BitFramingReg, 0x07);

    return RC522_Transceive(dev, reqa, 1, back, &back_len, &valid_bits);
}

uint8_t RC522_ReadUID(RC522_Handle_t *dev, uint8_t uid[10], uint8_t *uid_len)
{
    uint8_t cmd[2] = { PICC_ANTICOLL, 0x20 };
    uint8_t back[10] = {0};
    uint8_t back_len = sizeof(back);
    uint8_t valid_bits = 0;

    RC522_WriteReg(dev, BitFramingReg, 0x00);

    if (!RC522_Transceive(dev, cmd, 2, back, &back_len, &valid_bits))
        return 0;

    if (back_len < 5) return 0;

    /* BCC check */
    uint8_t bcc = back[0] ^ back[1] ^ back[2] ^ back[3];
    if (bcc != back[4]) return 0;

    uid[0] = back[0];
    uid[1] = back[1];
    uid[2] = back[2];
    uid[3] = back[3];
    *uid_len = 4;

    return 1;
}