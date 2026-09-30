from PyQt6.QtWidgets import QLineEdit, QWidget, QLabel, QVBoxLayout, QHBoxLayout, QPushButton, QFormLayout, QGroupBox
from PyQt6.QtGui import QFont

class SettingPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        main_layout = QVBoxLayout()
        pid_input_bredde = 80; 
        title = QLabel("System Instillinger")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        main_layout.addWidget(title)
        

        group_box = QGroupBox("PID-Parametere") 
        pid_form_layout =QFormLayout();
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
        
        group_box.setLayout(pid_form_layout)
        form_container_layout = QHBoxLayout(); 
        form_container_layout.addWidget(group_box)
        form_container_layout.addStretch()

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

    def handleSave(self):
        print("Saved!!!")

    def handleReset(self):
        print("Resttting.....!!!")

    def getSettingsData(self):
        """Returns settings from the settings page"""
        return {
                "p_ledd": self.p_ledd.text(),
                "i_ledd": self.i_ledd.text(),
                "d_ledd": self.d_ledd.text(),
                }
if __name__ =='__main__':
    print("This file is not main to be run")



