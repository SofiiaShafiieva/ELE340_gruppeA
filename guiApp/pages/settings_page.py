from PyQt6.QtWidgets import QComboBox, QLineEdit, QWidget, QLabel, QVBoxLayout, QHBoxLayout, QPushButton, QFormLayout, QGroupBox
from PyQt6.QtGui import QFont

from serial.tools import list_ports
from pymodbus.client import ModbusSerialClient
from pymodbus.exceptions import ModbusException

def int32_from_registers(regs):
    value = (regs[0] << 16) | regs[1]

    if value >= 0x80000000:
        value -= 0x100000000

    return value

class SettingPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        main_layout = QVBoxLayout()
        pid_input_bredde = 80; 
        title = QLabel("System Instillinger")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        main_layout.addWidget(title)

        # Connection
        self.connectionStatus = False
        
        # PID 
        pid_box = QGroupBox("PID-Parametere") 
        pid_form_layout = QFormLayout();
        # Configure text fields (small width for numbers)
        self.p_ledd = QLineEdit("Default")
        self.p_ledd.setFixedWidth(pid_input_bredde)

        self.i_ledd = QLineEdit("Demo")
        self.i_ledd.setFixedWidth(pid_input_bredde)

        self.d_ledd = QLineEdit("Yuuuuuo!!!")
        self.d_ledd.setFixedWidth(pid_input_bredde)

        # 3. Add rows to the form (Label, Input Widget)
        pid_form_layout.addRow("P:", self.p_ledd)
        pid_form_layout.addRow("I: ", self.i_ledd)
        pid_form_layout.addRow("D: ", self.d_ledd)
        
        pid_box.setLayout(pid_form_layout)

        # Connection
        self.connection_box = QGroupBox(f"Connection status: {self.connectionStatus}") 
        if self.connectionStatus:
            self.connection_box.setStyleSheet("""
            QGroupBox {
            color: green;
            }
            """)
        else:
            self.connection_box.setStyleSheet("""
            QGroupBox {
            color: red;
            }
                                              """)
        connection_form_layout =QFormLayout()
        self.connection_port = QComboBox()
        self.connection_port.addItems(["Placeholder"])
        self.connection_baudrate = QLineEdit("115200")

        self.connect_btn = QPushButton("Connect")
        self.connect_btn.clicked.connect(self.handleConnect)
        self.refresh_btn = QPushButton("Refresh")
        self.refresh_btn.clicked.connect(self.handleRefresh)
        # 3. Add rows to the form (Label, Input Widget)
        connection_form_layout.addRow("Connection Port:", self.connection_port)
        connection_form_layout.addRow("Baud Rate: ", self.connection_baudrate)
        connection_form_layout.addRow(self.connect_btn)
        connection_form_layout.addRow(self.refresh_btn)
        
        self.connection_box.setLayout(connection_form_layout)

        form_container_layout = QHBoxLayout(); 
        form_container_layout.addWidget(pid_box)
        form_container_layout.addWidget(self.connection_box)

        main_layout.addLayout(form_container_layout)

        main_layout.addStretch()
       
        button_layout = QHBoxLayout()
        button_layout.addStretch()
        self.reset_button = QPushButton("Tilbakestill")
        self.reset_button.clicked.connect(self.handleReset)

        self.save_button = QPushButton("Lagre")
        self.save_button.clicked.connect(self.handleSave)

        button_layout.addWidget(self.reset_button)
        button_layout.addWidget(self.save_button)

        main_layout.addLayout(button_layout)
        self.setLayout(main_layout)

    def handleConnect(self):

        client = ModbusSerialClient(port=self.connection_port.currentText(),baudrate=int(self.connection_baudrate.text()),bytesize=8,parity="N",stopbits=1,timeout=2)
        if client.connect():
            try:
                result = client.read_holding_registers(address=1, count=2, device_id=10)
                print(int32_from_registers((result.registers))/1000)
                self.connectionStatus = True
                self.connection_box.setStyleSheet("""QGroupBox {color: green}""")
                self.connection_box.setTitle(f"connection status: {self.connectionStatus}") 
            except ModbusException as e:
                print(e)
            finally:
                client.close()

        else:
            print("not connected")
            print(self.connection_port.currentText())

    def handleSave(self):
        print("Saved!!!")

    def handleReset(self):
        print("Resttting.....!!!")

    def handleRefresh(self):
        self.connection_port.clear()
        for port in list_ports.comports():
            self.connection_port.addItem(port.device)

        self.connectionStatus = False
        self.connection_box.setStyleSheet("""QGroupBox {color: red}""")
        self.connection_box.setTitle(f"connection status: {self.connectionStatus}") 

    def getSettingsData(self):
        """Returns settings from the settings page"""
        return {
                "p_ledd": self.p_ledd.text(),
                "i_ledd": self.i_ledd.text(),
                "d_ledd": self.d_ledd.text(),
                "connection_port": self.connection_port.currentData(),
                "connection_baudrate": self.connection_baudrate.text(),
                }
if __name__ =='__main__':
    print("This file is not main to be run")



