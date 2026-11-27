import pyqtgraph as pg
from PyQt6.QtGui import QFont
from PyQt6.QtWidgets import QLabel, QVBoxLayout, QWidget

from tools import MeasurementData


class DashboardPage(QWidget):
    def __init__(self, modbus, AppLogger) -> None:
        super().__init__()
        layout = QVBoxLayout()
        self.AppLogger = AppLogger
        self.ModBusThread = modbus
        # Title and connection info
        self.title = QLabel("Akselerometermålinger")
        self.title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        self.connection_status = QLabel("Gå til instillinger for å koble til en node")
        self.connection_status.setStyleSheet("QLabel {color:red}")
        self.connection_status.setFont(QFont("Arial", 16, QFont.Weight.Bold))
        layout.addWidget(self.title)
        layout.addWidget(self.connection_status)
        self.time = list()
        self.x_cor = list()
        self.y_cor = list()
        self.z_cor = list()

        app_bg = self.palette().color(self.backgroundRole())
        graphics = pg.GraphicsLayoutWidget()
        graphics.setBackground(app_bg)
        pg.setConfigOption("foreground", "w")
        plot_widget = pg.PlotWidget()

        # Plot 1
        self.distance_plot = graphics.addPlot(row=0, col=0, title="X-Axis")
        self.distance_plot.addLegend()
        self.distance_plot.showGrid(x=True, y=True)
        self.distance_plot.setLabel("left", "X-axsis")
        self.distance_curve = self.distance_plot.plot(
            [], [], pen=pg.mkPen("r", width=2), name="x"
        )

        # Plot 2
        self.speed_plot = graphics.addPlot(row=1, col=0, title="Y-Axis")
        self.speed_plot.setXLink(self.distance_plot)
        self.speed_plot.addLegend()
        self.speed_plot.showGrid(x=True, y=True)
        self.speed_plot.setLabel("left", "Y-axsis")
        self.speed_curve = self.speed_plot.plot(
            [], [], pen=pg.mkPen("g", width=2), name="y"
        )

        # Plot 3
        self.accel_plot = graphics.addPlot(row=2, col=0, title="Z-Axis")
        self.accel_plot.setXLink(self.distance_plot)
        self.accel_plot.addLegend()
        self.accel_plot.showGrid(x=True, y=True)
        self.accel_plot.setLabel("left", "Z-axis")
        self.accel_plot.setLabel("bottom", "Time (s)")
        self.accel_curve = self.accel_plot.plot(
            [], [], pen=pg.mkPen("y", width=2), name="z"
        )

        layout.addWidget(graphics)

        self.ModBusThread.data_received.connect(self.update_graph)
        self.ModBusThread.connection_status.connect(self.update_connectionlabel)
        self.setLayout(layout)

    def update_title(self, data):
        self.title.setText(f"info {data}")

    def update_connectionlabel(self, value):
        if value:
            self.connection_status.setText("Koblet til")
            self.connection_status.setStyleSheet("QLabel {color:green}")
        else:
            self.connection_status.setText(
                "Gå til instillinger for å koble til en node"
            )
            self.connection_status.setStyleSheet("QLabel {color:red}")

    def update_graph(self, data : MeasurementData):
        self.time.append(data.time)
        self.x_cor.append(data.aksel[0])
        self.y_cor.append(data.aksel[1])
        self.z_cor.append(data.aksel[2])

        self.distance_curve.setData(self.time, self.x_cor)
        self.speed_curve.setData(self.time, self.y_cor)
        self.accel_curve.setData(self.time, self.z_cor)


if __name__ == "__main__":
    print("This file is not main to be run")
