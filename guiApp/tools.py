import struct
from dataclasses import dataclass

import numpy as np

DIST_MM = np.array([200, 220, 240, 260, 280, 300, 320, 340, 360, 380, 400, 420, 440, 460, 480, 500, 520, 540, 560, 580, 600, 650, 700, 750, 800, 850, 900, 950, 1000, 1050, 1100, 1150, 1200]);
ADC_VERDI_B = np.array([2917 , 2800, 2630,2440, 2270, 2100, 1950, 1815, 1713, 1590, 1500, 1400, 1320, 1240, 1165, 1107, 1025, 975, 918, 870, 813, 710, 650, 570, 510, 460, 390, 360, 311, 290, 235, 214, 200]);
ADC_VERDI_B = ADC_VERDI_B[::-1]
DIST_ASC = DIST_MM[::-1]
ADC_VERDI_V = (ADC_VERDI_B * 3)/4096;
ADC_VERDI_V = ADC_VERDI_V; # -0.327 i bias

def volt_to_mm(measured_volt: float) -> float:
    # Automatically clamps values outside [0.5, 4.5] to the min/max mm

    return float(np.interp(measured_volt, ADC_VERDI_V, DIST_ASC))


def float_to_registers(value):
    value = float(value)
    data = struct.pack(">f", value)
    return list(struct.unpack(">HH", data))

def float_from_registers(regs):
    data = struct.pack(">HH", regs[0], regs[1])
    return struct.unpack(">f", data)[0] 

def int32_from_registers(regs):
    value = (regs[0] << 16) | regs[1]

    if value >= 0x80000000:
        value -= 0x100000000

    return value

def int32_to_registers(value):
    value &= 0xFFFFFFFF
    high = (value >> 16) & 0xFFFF
    low = value & 0xFFFF
    return [high, low]

@dataclass
class MeasurementData:
    time: float
    aksel: list[int]
    sensor_mm: float
    paadrag: int
    avvik: int
    motor_status:int
    referanse: int
    pid: list[int]

if __name__ == "__main__":
    print(ADC_VERDI_V)
    print("tools.py is not ment to be run")
