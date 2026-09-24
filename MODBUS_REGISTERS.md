Modbus registers map, will be updated while adding new registers.
Each register is 16 bits, to read a 32-bit value need to read 2 registers.

Currently supported functions:
0x3 - read holding registers
0x6 - write single holding register
0x10 - write multiple holding registers
Possible to add more if needed.

Currently supporting holding registers which are input/output.
Possible to add input registers which are just output.

Communication with PC USB (UART2)
Communication between nodes RS-422 (UART3) PB10-TX PB11-RX

| Address | Name | Type |  Description |
|---------|------|------|-------------|
| 0 | MB_REG_SLAVE_ID | uint16 |  PC device ID | 
| 1 | MB_REG_UPTIME| uint32 |  MCU uptime (ms) |
| 3 | MB_REG_CRC_VERSION| uint16| CRC version |
|  |                   |        |            |
|  |                   |        |            |
|10|  MB_REG_MODE |uint16| Operating mode 1=sensor_node 0=motor_node|
|11|  MB_REG_CMD|uint16| Command to execute (now no commands are supported)|
|  |                   |        |            |
|  |                   |        |            |
|20|MB_REG_X_SENSOR_DATA|int32|Data from gyro sensor x-axis|
|22|MB_REG_Y_SENSOR_DATA|int32|Data from gyro sensor y-axis|
|22|MB_REG_Z_SENSOR_DATA|int32|Data from gyro sensor z-axis|

