import time

from pymodbus.client import ModbusSerialClient
from pymodbus.exceptions import ModbusException
from PyQt6.QtCore import QThread, pyqtSignal

from logger import AppLogger
from tools import (
    MeasurementData,
    float_from_registers,
    float_to_registers,
    int32_from_registers,
    int32_to_registers,
    volt_to_mm,
)

SAMPLETIME = 0.5

class ModBusWorker(QThread):
    data_received = pyqtSignal(object)
    connection_status = pyqtSignal(bool)

    def __init__(self):
        super().__init__()
        self.port = ""
        self.baudrate = 0
        self.running = False
        self.start_time = 0
        self.pending_pid = None
        self.pending_referanse = None

    def setConnection(self, port, baudrate, running):
        self.port = port
        self.baudrate = baudrate
        self.running = running
        if not self.start_time:
            self.start_time = time.time()
            
    def sendREF(self, ref:int):
        self.pending_referanse = int32_to_registers(ref)
    
    def sendPID(self,p:float, i:float, d:float):
        p = float_to_registers(p)
        i = float_to_registers(i)
        d = float_to_registers(d)
        self.pending_pid = p + i + d 

    def run(self):

        self.client = ModbusSerialClient(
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
            if not self.client.connected:
                self.client.connect()
            if self.client.connected:
                try:
                    # 2. Read holding registers (Address 0, quantity 5)
                    # Note: 'slave' parameter specifies the uC device address on the bus
                    result_aksel = self.client.read_holding_registers(
                        address=20, count=6, device_id=10
                    )

                    if result_aksel.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding registe 20")
                        continue
                        
                    result_referanse = self.client.read_holding_registers(
                        address=46, count=2, device_id=10
                    )

                    if result_referanse.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding registe 46")
                        continue

                    result_sensor = self.client.read_holding_registers(
                        address=30, count=1, device_id=10
                    )

                    if result_sensor.isError():
                        # Modbus-specific error (e.g., Exception Response from uC)
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding register 30")
                        continue

                    result_paadrag = self.client.read_holding_registers(
                        address=33, count=2, device_id=10
                    )
                    if result_paadrag.isError():
                        self.connection_status.emit(False)
                        AppLogger.log("Error in reading holding register 33")
                        continue

                    result_pid = self.client.read_holding_registers(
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
                    sensor_mm = volt_to_mm((result_sensor.registers[0]*3)/4096) # Konvertering fra adc->volt
                    p = float_from_registers(result_pid.registers[0:2])
                    i = float_from_registers(result_pid.registers[2:4])
                    d = float_from_registers(result_pid.registers[4:6])
                    paadrag = int32_from_registers(result_paadrag.registers[0:2])
                    referanse = int32_from_registers(result_referanse.registers[0:2])

                    new_data = MeasurementData(
                            time=time_ran,
                            aksel=[x,y,z],
                            sensor_mm=round(sensor_mm,1),
                            paadrag = paadrag,
                            referanse=referanse,
                            pid=[p,i,d],
                            )
                    self.data_received.emit(new_data)
                    AppLogger.log(f"Millimeter: {round(sensor_mm,1)} |  PID ( {p}, {i}, {d}) | referanse {referanse}")

                    ## Skriv til PID register
                    if self.pending_pid is not None:
                         result_write = self.client.write_registers(
                                    address=40,
                                    values=self.pending_pid,
                                    device_id=10
                                )
                         if result_write.isError():
                             AppLogger.log("Error setting PID")
                         self.pending_pid = None

                    if self.pending_referanse is not None:
                         result_write = self.client.write_registers(
                                    address=46,
                                    values=self.pending_referanse,
                                    device_id=10
                                )
                         if result_write.isError():
                             AppLogger.log("Error setting Reference")
                         self.pending_referanse = None

                except ModbusException as e:
                    # Serial/Hardware communication error<D-s>
                    self.connection_status.emit(False)
                    AppLogger.log(f"Modbus Exception: {e}")
            else:
                self.connection_status.emit(False)

            time.sleep(SAMPLETIME)

            # Clean closure when thread stops
        self.client.close()

    def stop(self):
        self.connection_status.emit(False)
        self.running = False
        self.wait()


ModBusThread = ModBusWorker()
