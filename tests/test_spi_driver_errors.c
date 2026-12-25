#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "spi_common/spi_common.h"
#include "spi_devices/adc/MCP3202/mcp3202.h"
#include "spi_devices/adc/MCP3204/mcp3204.h"
#include "spi_devices/dac/DAC102S085/dac102S085.h"
#include "spi_devices/io/MCP23S08/mcp23s08.h"
#include "spi_devices/io/MCP23x17/mcp23x17.h"
#include "spi_devices/rtdd/MAX31865/max31865.h"

#define SPI_TEST_ERROR 0x101

#define TEST_ASSERT_EQUAL_INT(expected, actual)                                                         \
    do {                                                                                               \
        long long expected_value = (expected);                                                         \
        long long actual_value = (actual);                                                             \
        if (expected_value != actual_value) {                                                          \
            fprintf(stderr, "%s:%d: expected %lld, got %lld\n", __FILE__, __LINE__,                  \
                    expected_value, actual_value);                                                     \
            exit(EXIT_FAILURE);                                                                        \
        }                                                                                              \
    } while (0)

typedef struct {
    int result;
    int fail_on_call;
    int calls;
    int cs_level;
    uint8_t read_data[64];
} fake_spi_t;

static int fake_spi_exchange(uint8_t *writebuf, uint8_t *readbuf, size_t length, void *user_data) {
    fake_spi_t *fake = user_data;
    (void)writebuf;

    fake->calls++;
    if (readbuf != NULL) {
        memcpy(readbuf, fake->read_data, length);
    }
    return fake->fail_on_call == 0 || fake->fail_on_call == fake->calls ? fake->result : 0;
}

static int fake_spi_cs_control(int level, void *user_data) {
    fake_spi_t *fake = user_data;
    fake->cs_level = level;
    return 0;
}

static spi_driver_t fake_spi_driver(fake_spi_t *fake) {
    return SPI_DRIVER(fake_spi_exchange, fake_spi_cs_control, fake);
}

static void test_mcp3204_propagates_spi_failure_and_releases_cs(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);
    uint16_t value = 0xA55A;

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp3204_read_adc_channel(
                              driver, MCP3204_INPUT_MODE_SINGLE_ENDED, MCP3204_CHANNEL_CH0, &value));
    TEST_ASSERT_EQUAL_INT(0xA55A, value);
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);

    fake.result = 0;
    fake.read_data[1] = 0x0B;
    fake.read_data[2] = 0xCD;
    TEST_ASSERT_EQUAL_INT(0, mcp3204_read_adc_channel(
                                 driver, MCP3204_INPUT_MODE_SINGLE_ENDED, MCP3204_CHANNEL_CH0, &value));
    TEST_ASSERT_EQUAL_INT(0xBCD, value);
}

static void test_mcp3202_propagates_spi_failure_and_releases_cs(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);
    uint16_t value = 0xA55A;

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp3202_read_adc_channel(driver, SPI_ADC_CH1, &value));
    TEST_ASSERT_EQUAL_INT(0xA55A, value);
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);

    fake.result = 0;
    fake.read_data[0] = 0x05;
    fake.read_data[1] = 0xE6;
    fake.read_data[2] = 0x80;
    TEST_ASSERT_EQUAL_INT(0, mcp3202_read_adc_channel(driver, SPI_ADC_CH1, &value));
    TEST_ASSERT_EQUAL_INT(0xBCD, value);
}

static void test_max31865_propagates_read_and_write_errors(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);
    uint16_t resistance = 0xA55A;
    uint8_t status = 0x5A;
    double temperature = 123.0;

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, max31865_read_resistance(driver, &resistance));
    TEST_ASSERT_EQUAL_INT(0xA55A, resistance);
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, max31865_status(driver, &status));
    TEST_ASSERT_EQUAL_INT(0x5A, status);
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, max31865_set_wires(driver, MAX31865_THREE_WIRES));
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, max31865_set_high_threshold(driver, 1000));
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, max31865_read_temperature(4000.0, driver, &temperature));
    TEST_ASSERT_EQUAL_INT(123, (int)temperature);
}

static void test_dac_propagates_write_error(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR,
                          dac102S085_set(driver, DAC102S085_DAC_CHANNEL_A, 512));
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);
}

static void test_mcp23_getters_preserve_outputs_on_spi_error(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);
    uint8_t reg8 = 0xA5;
    uint16_t reg16 = 0xA55A;
    int level = 1;

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23s08_get_gpio_register(driver, 0x40, &reg8));
    TEST_ASSERT_EQUAL_INT(0xA5, reg8);
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23s08_get_gpio_level(driver, 0x40, MCP23S08_GPIO_1, &level));
    TEST_ASSERT_EQUAL_INT(1, level);

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23x17_get_gpio_register(driver, 0x40, &reg16));
    TEST_ASSERT_EQUAL_INT(0xA55A, reg16);
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23x17_get_gpio_direction_register(driver, 0x40, &reg16));
    TEST_ASSERT_EQUAL_INT(0xA55A, reg16);
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23x17_get_iocon_register(driver, 0x40, &reg8));
    TEST_ASSERT_EQUAL_INT(0xA5, reg8);
    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23x17_get_gpio_level(driver, 0x40, MCP23X17_GPIO_A0, &level));
    TEST_ASSERT_EQUAL_INT(1, level);
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);
}

static void test_mcp23x17_init_stops_after_spi_error(void) {
    fake_spi_t fake = {.result = SPI_TEST_ERROR, .fail_on_call = 2, .cs_level = 1};
    spi_driver_t driver = fake_spi_driver(&fake);

    TEST_ASSERT_EQUAL_INT(SPI_TEST_ERROR, mcp23x17_init(driver, 0x40, 1));
    TEST_ASSERT_EQUAL_INT(2, fake.calls);
    TEST_ASSERT_EQUAL_INT(1, fake.cs_level);
}

int main(void) {
    test_mcp3202_propagates_spi_failure_and_releases_cs();
    test_mcp3204_propagates_spi_failure_and_releases_cs();
    test_max31865_propagates_read_and_write_errors();
    test_dac_propagates_write_error();
    test_mcp23_getters_preserve_outputs_on_spi_error();
    test_mcp23x17_init_stops_after_spi_error();
    puts("SPI driver error tests passed");
    return 0;
}
