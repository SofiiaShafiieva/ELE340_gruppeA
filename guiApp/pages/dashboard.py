from PyQt6.QtWidgets import QWidget, QLabel, QVBoxLayout
from PyQt6.QtGui import QFont
from .dummydata import reference_distance_cm ,distance_cm, speed_mps, acceleration_mps2, time_s
import pyqtgraph as pg
class DashboardPage(QWidget):
    def __init__(self) -> None:
        super().__init__()
        layout = QVBoxLayout()
        
        title = QLabel("System Dashboard")
        title.setFont(QFont("Arial", 24, QFont.Weight.Bold))
        layout.addWidget(title)
        app_bg = self.palette().color(self.backgroundRole())
        graphics = pg.GraphicsLayoutWidget()
        graphics.setBackground(app_bg)
        pg.setConfigOption("foreground", "w")
        plot_widget = pg.PlotWidget()

        # Plot 1
        self.distance_plot = graphics.addPlot(row=0, col=0, title="Distance")
        self.distance_plot.addLegend()
        self.distance_plot.showGrid(x=True, y=True)
        self.distance_plot.setLabel("left", "distance (cm)")
        # Ref
        self.distance_plot.plot(
        time_s,
        reference_distance_cm,
        pen=pg.mkPen("r", width=2),
        name="Reference")
        # Actual
        self.distance_plot.plot(
        time_s,
        distance_cm,
        pen=pg.mkPen("b", width=2),
        name="Distance (cm)",
        )
        
        # Plot 2
        self.speed_plot = graphics.addPlot(
        row=1, col=0, title="Speed")

        self.speed_plot.setXLink(self.distance_plot)
        self.speed_plot.showGrid(x=True, y=True)
        self.speed_plot.setLabel("left", "Speed (m/s)")
        self.speed_plot.plot(
        time_s, speed_mps,
        pen=pg.mkPen('g', width=2)
        )

        # Plot 3
        self.accel_plot = graphics.addPlot(
        row=2, col=0, title="Acceleration")


        self.accel_plot.setXLink(self.distance_plot)
        self.accel_plot.showGrid(x=True, y=True)
        self.accel_plot.setLabel("left", "Accel (m/s²)")
        self.accel_plot.setLabel("bottom", "Time (s)")
        self.accel_plot.plot(
        time_s, acceleration_mps2,
        pen=pg.mkPen('y', width=2)
        )
        # Speed
        plot_widget.plot(
        time_s,
        speed_mps,
        pen=pg.mkPen("g", width=2),
        name="Speed (m/s)"
        )
        # Acceleration
        plot_widget.plot(
        time_s,
        acceleration_mps2,
        pen=pg.mkPen("y", width=2),
        name="Acceleration (m/s²)"
        )
        layout.addWidget(graphics)
        
        self.setLayout(layout)

if __name__ =='__main__':
    print("This file is not main to be run")
