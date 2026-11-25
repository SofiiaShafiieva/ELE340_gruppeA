import struct
import time

from pymodbus.client import ModbusSerialClient
from pymodbus.exceptions import ModbusException
from PyQt6.QtCore import QThread, pyqtSignal

from logger import AppLogger
from tools import volt_to_mm

SAMPLETIME = 0.1

def float_from_registers(regs):
    data = struct.pack(">HH", regs[0], regs[1])
    return struct.unpack(">f", data)[0]

def int32_from_registers(regs):
    value = (regs[0] << 16) | regs[1]

    if value >= 0x80000000:
        value -= 0x100000000

    return value

class ModBusWorker(QThread):
    data_received = pyqtSignal(list)
    connection_status = pyqtSignal(bool)

    def __init__(self):
        super().__init__()
        self.port = ""
        self.baudrate = 0
        self.running = False
        self.start_time = 0

    def setConnection(self, port, baudrate, running):
        self.port = port
        self.baudrate = baudrate
        self.running = running
        if not self.start_time:
            self.start_time = time.time()

    def run(self):

        client = ModbusSerialClient(
            port=self.port,
            baudrate=self.baudrate,
            bytesize=8,
            parity="N",
            stopbits=1,
            timeout=1,
        )
        AppLogger.log(f"Connected to {self.port} : {self.baudrate}")

        while self.running:

            # Try to connect if not already connected
            if not client.connected:
                client.connect()
            if client.connected:
                try:
                    # 2. Read holding registers (Address 0, quantity 5)
                    # Note: 'slave' parameter specifies the uC device address on the bus
                    result_aksel = client.read_holding_registers(
                        address=20, count=6, device_id=10
                    )

                    if result_aksel.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding registe 20")
                        continue

                    result_sensor = client.read_holding_registers(
                        address=30, count=1, device_id=10
                    )

                    if result_sensor.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding register 30")
                        continue

                    result_pid = client.read_holding_registers(
                        address=40, count=6, device_id=10
                    )

                    if result_pid.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding register 40")
                        continue

                    self.connection_status.emit(True)
                    # result.registers is a list of integers
                    x = int32_from_registers(result_aksel.registers[0:2])
                    y = int32_from_registers(result_aksel.registers[2:4])
                    z = int32_from_registers(result_aksel.registers[4:6])
                    time_ran = round(time.time() - self.start_time, 3)

                    sensor_m_bit = result_sensor.registers[0]
                    sensor_m_volt = (sensor_m_bit*3)/4096
                    sensor_mm = volt_to_mm(sensor_m_volt)


                    p = float_from_registers(result_pid.registers[0:2])
                    i = float_from_registers(result_pid.registers[2:4])
                    d = float_from_registers(result_pid.registers[4:6])

                    self.data_received.emit([time_ran, x, y, z, sensor_mm,p,i,d])
                    AppLogger.log(f"Millimeter: {sensor_mm} | volt: {sensor_m_volt} | PID ( {p}, {i}, {d})")

                except ModbusException as e:
                    # Serial/Hardware communication error
                    self.connection_status.emit(False)
                    AppLogger.log(f"Modbus Exception: {e}")
                    continue
            else:
                self.connection_status.emit(False)

            time.sleep(SAMPLETIME)

            # Clean closure when thread stops
            client.close()

    def stop(self):
        self.connection_status.emit(False)
        self.running = False
        self.wait()


ModBusThread = ModBusWorker()
