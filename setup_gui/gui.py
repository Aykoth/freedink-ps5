"""FreeDink PS5 Setup — Linux prototype."""
import sys
import os
from pathlib import Path
from PyQt6.QtCore import QProcess
from PyQt6.QtWidgets import (QApplication, QWidget, QVBoxLayout, QFormLayout,
    QHBoxLayout, QLabel, QLineEdit, QPushButton, QFileDialog, QPlainTextEdit,
    QProgressBar, QSpinBox, QMessageBox)

class Setup(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("FreeDink PS5 Setup — PPSA89215")
        self.resize(820, 620)
        layout = QVBoxLayout(self)
        layout.addWidget(QLabel("<h1>FreeDink PS5 Setup</h1>Native build assistant · Linux prototype · BYOA"))
        form = QFormLayout()
        layout.addLayout(form)
        self.fields = {}
        self.browse = []
        for key, label, value in (
            ("sdk", "PS5 SDK", "/opt/ps5-payload-sdk"),
            ("reference", "Native tooling", os.environ.get("SYOBON_ROOT", str(Path.home() / "ps5-ports/syobon-reference"))),
            ("artwork", "Authorized artwork", ""),
            ("output", "Output directory", str(Path.home() / "FreeDink-PS5-output"))):
            row = QHBoxLayout()
            field = QLineEdit(value)
            button = QPushButton("Browse…")
            button.clicked.connect(lambda _, f=field: self.choose(f))
            row.addWidget(field)
            row.addWidget(button)
            form.addRow(label, row)
            self.fields[key] = field
            self.browse.append(button)
        self.jobs = QSpinBox()
        self.jobs.setRange(1, 64)
        self.jobs.setValue(4)
        form.addRow("Parallel jobs", self.jobs)
        layout.addWidget(QLabel("Game data is supplied separately. No campaign files are downloaded or bundled."))
        self.progress = QProgressBar()
        layout.addWidget(self.progress)
        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        layout.addWidget(self.log)
        self.start = QPushButton("Build FreeDink for PS5")
        layout.addWidget(self.start)
        self.start.clicked.connect(self.run)
        self.process = QProcess(self)
        self.process.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels)
        self.process.readyReadStandardOutput.connect(self.read)
        self.process.finished.connect(self.finished)
        self.process.errorOccurred.connect(self.error)
    def choose(self, field):
        path = QFileDialog.getExistingDirectory(self, "Select directory", field.text())
        if path:
            field.setText(path)
    def busy(self, value):
        for widget in [self.start, self.jobs, *self.fields.values(), *self.browse]:
            widget.setEnabled(not value)
    def run(self):
        if any(not f.text().strip() for f in self.fields.values()):
            QMessageBox.warning(self, "Missing path", "Select all required directories.")
            return
        args = ["-u", str(Path(__file__).with_name("backend.py"))]
        for key, field in self.fields.items():
            args += ["--"+key, field.text()]
        args += ["--jobs", str(self.jobs.value())]
        self.log.clear()
        self.progress.setRange(0, 0)
        self.busy(True)
        self.process.start(sys.executable, args)
    def read(self):
        self.log.insertPlainText(bytes(self.process.readAllStandardOutput()).decode("utf-8", errors="replace"))
        self.log.ensureCursorVisible()
    def finished(self, code, status):
        self.read()
        self.progress.setRange(0, 100)
        self.progress.setValue(100 if code == 0 and status == QProcess.ExitStatus.NormalExit else 0)
        self.busy(False)
        self.log.appendPlainText("Build completed." if code == 0 and status == QProcess.ExitStatus.NormalExit else "Build failed; review the log.")
    def error(self, error):
        self.log.appendPlainText(self.process.errorString())
        if error == QProcess.ProcessError.FailedToStart:
            self.progress.setRange(0, 100)
            self.busy(False)
    def closeEvent(self, event):
        if self.process.state() != QProcess.ProcessState.NotRunning:
            QMessageBox.information(self, "Build running", "Wait for the build to finish before closing.")
            event.ignore()
        else:
            event.accept()

if __name__ == "__main__":
    app = QApplication(sys.argv)
    window = Setup()
    window.show()
    sys.exit(app.exec())
