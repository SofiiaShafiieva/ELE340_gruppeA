import struct
import time

from pymodbus.client import ModbusSerialClient  # pip install pymodbys

PORT = "/dev/tty.usbserial-AI03ZLT9"

client = ModbusSerialClient(
    port=PORT, baudrate=115200, bytesize=8, parity="N", stopbits=1, timeout=1
)


# Some standard basic functions to get 32-bit values from and to registers
def int32_to_registers(value):
    return [(value >> 16) & 0xFFFF, value & 0xFFFF]


def int32_from_registers(regs):
    value = (regs[0] << 16) | regs[1]

    if value >= 0x80000000:
        value -= 0x100000000

    return value


def uint32_from_registers(regs):
    value = (regs[0] << 16) | regs[1]
    return value


def float_to_registers(value):
    data = struct.pack(">f", value)
    return list(struct.unpack(">HH", data))


def float_from_registers(regs):
    data = struct.pack(">HH", regs[0], regs[1])
    return struct.unpack(">f", data)[0]


def main():
    if not client.connect():
        print("Cannot open serial port")
        exit()
    # Setting MCU to motor_node, check ModbusRTU.h for addresses of registers
    write_result = client.write_register(address=10, value=0, device_id=10)
    while True:
        # Reading sensor data
        result = client.read_holding_registers(address=20, count=6, device_id=10)
        print(result.registers)
        time.sleep(1)
    client.close()


if __name__ == "__main__":
    main()

