import sys
from PyQt6.QtCore import Qt
from PyQt6.QtWidgets import QApplication, QMainWindow, QLabel

class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()

        # Define window characteristics
        self.setWindowTitle("My First PyQt6 App")
        self.resize(400, 200)

        # Create a text widget
        label = QLabel("Hello World!", self)
        
        # Center the text within the label widget
        label.setAlignment(Qt.AlignmentFlag.AlignCenter)
        
        # Position the label as the central display of the window
        self.setCentralWidget(label)

if __name__ == "__main__":
    # 1. Initialize the application handler
    app = QApplication(sys.argv)

    # 2. Instantiate and display the main interface window
    window = MainWindow()
    window.show()

    # 3. Start the event loop and pass the exit code back to the system
    sys.exit(app.exec())
