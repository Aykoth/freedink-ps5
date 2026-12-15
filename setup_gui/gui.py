"""FreeDink PS5 Setup — Linux prototype."""
import sys
import os
from pathlib import Path
from PyQt6.QtCore import QProcess, Qt
from PyQt6.QtGui import QPixmap
from assets import inspect
from PyQt6.QtWidgets import (QApplication, QWidget, QVBoxLayout, QFormLayout,
    QHBoxLayout, QLabel, QLineEdit, QPushButton, QFileDialog, QPlainTextEdit,
    QProgressBar, QCheckBox, QMessageBox)

class Setup(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("FreeDink PS5 Setup — PPSA89215")
        self.resize(820, 820)
        layout = QVBoxLayout(self)
        layout.addWidget(QLabel("<h1>FreeDink PS5 Setup</h1>Native PS5 port · PPSA89215"))
        form = QFormLayout()
        layout.addLayout(form)
        self.fields = {}
        self.browse = []
        self.previews = {}
        for key, label, hint, helper in (
            ("assets", "Game assets folder", "Select your Dink game directory", "Original Dink Smallwood game assets."),
            ("icon", "Icon image", "Select image file", "Square image recommended · Used for icon0.png"),
            ("background", "Background image", "Select image file", "16:9 image recommended · Used for pic0.dds and pic1.dds"),
            ("output", "Output directory", "Select destination folder", "Location where the generated application will be saved.")):
            field = QLineEdit()
            field.setPlaceholderText(hint)
            button = QPushButton("Browse…")
            button.clicked.connect(lambda _, k=key: self.choose(k))
            row = QHBoxLayout()
            row.addWidget(field)
            row.addWidget(button)
            group = QVBoxLayout()
            group.addLayout(row)
            group.addWidget(QLabel(helper))
            if key in ("icon", "background"):
                preview = QLabel("No image selected")
                preview.setFixedHeight(76)
                self.previews[key] = preview
                group.addWidget(preview)
                field.textChanged.connect(lambda _, k=key: self.preview(k))
            form.addRow(label, group)
            self.fields[key] = field
            self.browse.append(button)
        layout.addWidget(QLabel("Supported image formats: PNG, JPG, JPEG and WebP."))
        layout.addWidget(QLabel("Background automatically converted to 3840 × 2160 BC7 DDS."))
        self.compress = QCheckBox("Compress game assets (recommended)")
        self.compress.setChecked(True)
        layout.addWidget(self.compress)
        helper = QLabel("Reduces package size and makes FTP transfers considerably faster. Game assets are automatically extracted on first launch.")
        helper.setWordWrap(True)
        layout.addWidget(helper)
        layout.addWidget(QLabel("Build and deployment log"))
        self.progress = QProgressBar()
        layout.addWidget(self.progress)
        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        layout.addWidget(self.log)
        self.start = QPushButton("Build FreeDink for PS5")
        layout.addWidget(self.start)
        self.start.setStyleSheet("QPushButton { background: #28563d; color: white; padding: 12px; font-weight: bold; border-radius: 6px; } QPushButton:disabled { background: #777; }")
        self.start.clicked.connect(self.run)
        self.process = QProcess(self)
        self.process.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels)
        self.process.readyReadStandardOutput.connect(self.read)
        self.process.finished.connect(self.finished)
        self.process.errorOccurred.connect(self.error)
    def choose(self, key):
        field = self.fields[key]
        if key in self.previews:
            path, _ = QFileDialog.getOpenFileName(self, "Select image", field.text(), "Images (*.png *.jpg *.jpeg *.webp)")
        else:
            path = QFileDialog.getExistingDirectory(self, "Select directory", field.text())
            if path and key == "output":
                path = str(Path(path) / "FreeDink-PS5-output")
        if path:
            field.setText(path)
    def preview(self, key):
        pix = QPixmap(self.fields[key].text())
        label = self.previews[key]
        if pix.isNull():
            label.setText("No valid image selected")
        else:
            label.setPixmap(pix.scaled(220, 76, Qt.AspectRatioMode.KeepAspectRatio, Qt.TransformationMode.SmoothTransformation))
    def busy(self, value):
        for widget in [self.start, self.compress, *self.fields.values(), *self.browse]:
            widget.setEnabled(not value)
    def run(self):
        if any(not f.text().strip() for f in self.fields.values()):
            QMessageBox.warning(self, "Missing path", "Select all required files and directories.")
            return
        try:
            _, _, warnings = inspect(self.fields["assets"].text())
        except (OSError, ValueError) as exc:
            QMessageBox.warning(self, "Invalid game assets", str(exc))
            return
        if warnings and QMessageBox.question(self, "Missing sound data assets", "\n".join(warnings)+"\nBuild anyway?") != QMessageBox.StandardButton.Yes:
            return
        args = ["-u", str(Path(__file__).with_name("workflow.py"))]
        for key, field in self.fields.items():
            args += ["--"+key, field.text()]
        if not self.compress.isChecked():
            args.append("--uncompressed")
        if warnings:
            args.append("--allow-missing-audio")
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
