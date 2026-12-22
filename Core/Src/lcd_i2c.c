#include "lcd_i2c.h"
#include "cmsis_os2.h"

#define LCD_BACKLIGHT  (0x08U)
#define LCD_EN         (0x04U)
#define LCD_RS         (0x01U)

static I2C_HandleTypeDef *lcd_i2c = NULL;
static uint8_t lcd_addr = 0U;

static void lcd_write_nibble(uint8_t nibble_high, uint8_t rs)
{
    if ((lcd_i2c == NULL) || (lcd_addr == 0U)) return;

    uint8_t data_high = (uint8_t)((nibble_high & 0xF0U) | LCD_BACKLIGHT | rs);
    uint8_t buf[2];
    buf[0] = (uint8_t)(data_high | LCD_EN);
    buf[1] = data_high;

    (void)HAL_I2C_Master_Transmit(lcd_i2c, lcd_addr, buf, 2U, 25U);
}

static void lcd_send_byte(uint8_t val, uint8_t rs)
{
    if ((lcd_i2c == NULL) || (lcd_addr == 0U)) return;

    uint8_t hi = (uint8_t)((val & 0xF0U) | LCD_BACKLIGHT | rs);
    uint8_t lo = (uint8_t)(((val << 4U) & 0xF0U) | LCD_BACKLIGHT | rs);
    uint8_t buf[4];
    buf[0] = (uint8_t)(hi | LCD_EN);
    buf[1] = hi;
    buf[2] = (uint8_t)(lo | LCD_EN);
    buf[3] = lo;

    (void)HAL_I2C_Master_Transmit(lcd_i2c, lcd_addr, buf, 4U, 25U);
}

static void lcd_send_cmd(uint8_t cmd)
{
    lcd_send_byte(cmd, 0U);
}

static uint8_t lcd_detect_address(I2C_HandleTypeDef *hi2c)
{
    /* Check the two most common PCF8574 backpack addresses first */
    const uint8_t common[2] = { (0x27U << 1U), (0x3FU << 1U) };
    for (uint8_t i = 0U; i < 2U; i++)
    {
        if (HAL_I2C_IsDeviceReady(hi2c, common[i], 2U, 25U) == HAL_OK)
        {
            return common[i];
        }
    }

    /* Fallback scan across full PCF8574/PCF8574A address range */
    for (uint8_t addr = 0x20U; addr <= 0x3FU; addr++)
    {
        uint8_t shifted = (uint8_t)(addr << 1U);
        if (HAL_I2C_IsDeviceReady(hi2c, shifted, 1U, 15U) == HAL_OK)
        {
            return shifted;
        }
    }

    return 0U;
}

bool LCD_Init(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == NULL) return false;

    lcd_i2c = hi2c;
    osDelay(50U);

    lcd_addr = lcd_detect_address(hi2c);
    if (lcd_addr == 0U) return false;

    /* Standard HD44780 4-bit initialization sequence */
    lcd_write_nibble(0x30U, 0U);
    osDelay(5U);
    lcd_write_nibble(0x30U, 0U);
    osDelay(2U);
    lcd_write_nibble(0x30U, 0U);
    osDelay(2U);
    lcd_write_nibble(0x20U, 0U); /* Switch to 4-bit mode */
    osDelay(2U);

    lcd_send_cmd(0x28U); /* 4-bit, 2 lines, 5x8 dots */
    lcd_send_cmd(0x0CU); /* Display ON, Cursor OFF */
    lcd_send_cmd(0x06U); /* Auto-increment cursor */
    LCD_Clear();

    return true;
}

void LCD_Clear(void)
{
    lcd_send_cmd(0x01U);
    osDelay(3U);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    uint8_t row_offset = (row == 0U) ? 0x00U : 0x40U;
    if (col > 15U) col = 15U;
    lcd_send_cmd((uint8_t)(0x80U | (row_offset + col)));
}

void LCD_Print(const char *str)
{
    if (str == NULL) return;
    while (*str != '\0')
    {
        lcd_send_byte((uint8_t)(*str), LCD_RS);
        str++;
    }
}
