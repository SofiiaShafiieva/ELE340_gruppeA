import time
from pdb import run

from pymodbus.client import ModbusSerialClient
from pymodbus.exceptions import ModbusException
from PyQt6.QtCore import QThread, pyqtSignal
from pyqtgraph.Qt import App

from logger import AppLogger

SAMPLETIME = 0.1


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
        self.port = str()
        self.baudrate = int()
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
                    result = client.read_holding_registers(
                        address=20, count=6, device_id=10
                    )

                    if result.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading from modbus")
                    else:
                        self.connection_status.emit(True)
                        # result.registers is a list of integers
                        x = int32_from_registers(result.registers[0:2])
                        y = int32_from_registers(result.registers[2:4])
                        z = int32_from_registers(result.registers[4:6])
                        time_ran = round(time.time() - self.start_time, 3)
                        self.data_received.emit([time_ran, x, y, z])
                        AppLogger.log(str([time_ran, x, y, z]))

                except ModbusException:
                    # Serial/Hardware communication error
                    self.connection_status.emit(False)
            else:
                self.connection_status.emit(False)

            # Poll interval (adjust as needed, 100ms-500ms is standard for RTU)
            time.sleep(SAMPLETIME)

            # Clean closure when thread stops
            client.close()

    def stop(self):
        self.connection_status.emit(False)
        self.running = False
        self.wait()


ModBusThread = ModBusWorker()
