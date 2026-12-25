cmake_minimum_required(VERSION 3.16)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(c_spi_drivers_tests C)
    include(CTest)
endif()

add_executable(c-spi-drivers-tests
    test_spi_driver_errors.c
    ../spi_common/spi_common.c
    ../spi_devices/adc/MCP3202/mcp3202.c
    ../spi_devices/adc/MCP3204/mcp3204.c
    ../spi_devices/dac/DAC102S085/dac102S085.c
    ../spi_devices/io/MCP23S08/mcp23s08.c
    ../spi_devices/io/MCP23x17/mcp23x17.c
    ../spi_devices/rtdd/MAX31865/max31865.c
)
target_include_directories(c-spi-drivers-tests PRIVATE ..)
set_target_properties(c-spi-drivers-tests PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
if(MSVC)
    target_compile_options(c-spi-drivers-tests PRIVATE /W4)
else()
    target_compile_options(c-spi-drivers-tests PRIVATE -Wall -Wextra)
    target_link_libraries(c-spi-drivers-tests PRIVATE m)
endif()
add_test(NAME c-spi-drivers-errors COMMAND c-spi-drivers-tests)
