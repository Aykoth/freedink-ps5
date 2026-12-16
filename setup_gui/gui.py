"""FreeDink PS5 Setup for Linux and Windows."""
import sys
import os
from pathlib import Path
from PyQt6.QtCore import QProcess, Qt
from PyQt6.QtGui import QPixmap
from assets import inspect
import hd_resources
from storage import STORAGES
from PyQt6.QtWidgets import (QApplication, QWidget, QVBoxLayout, QFormLayout,
    QHBoxLayout, QLabel, QLineEdit, QPushButton, QFileDialog, QPlainTextEdit,
    QProgressBar, QCheckBox, QMessageBox, QGroupBox, QSpinBox, QScrollArea, QComboBox)

class Setup(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("FreeDink PS5 Setup — RC3 development · PPSA89215")
        self.resize(790, 900)
        self.setStyleSheet("""
            QWidget { background: #121826; color: #e8edf5; font-size: 14px; }
            QLabel { background: transparent; }
            QLineEdit, QSpinBox, QPlainTextEdit { background: #121826; border: 1px solid #343e4e; border-radius: 8px; padding: 10px; selection-background-color: #376ba3; }
            QPushButton { background: #151d2b; border: 1px solid #343e4e; border-radius: 8px; padding: 11px; }
            QPushButton:hover { background: #233248; border-color: #77a9e6; }
            QPushButton:disabled, QCheckBox:disabled { color: #788393; }
            QGroupBox { border: 0; border-top: 1px solid #343e4e; margin-top: 20px; padding-top: 22px; font-weight: bold; }
            QGroupBox::title { subcontrol-origin: margin; left: 0; padding: 0 8px 0 0; }
            QScrollArea { border: 0; }
            QCheckBox { spacing: 9px; padding: 6px 0; }
            QProgressBar { border: 1px solid #343e4e; border-radius: 5px; text-align: center; }
            QProgressBar::chunk { background: #397b57; border-radius: 4px; }
        """)
        layout = QVBoxLayout(self)
        layout.setContentsMargins(18, 18, 18, 18)
        layout.setSpacing(16)
        layout.addWidget(QLabel("<span style='color:#77a9e6;font-size:24px'>🎮</span> <b style='font-size:20px'>FreeDink PS5 Setup</b><br>Native PS5 port · PPSA89215"))
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        content = QWidget()
        settings = QVBoxLayout(content)
        settings.setSpacing(14)
        scroll.setWidget(content)
        layout.addWidget(scroll, 3)
        files = QGroupBox()
        form = QVBoxLayout(files)
        form.setSpacing(16)
        settings.addWidget(files)
        self.fields = {}
        self.browse = []
        self.previews = {}
        for key, label, hint, helper in (
            ("assets", "Game assets folder", "Select the HD installation or the dink folder",
             "Select the installation for HD extras, or select dink for campaign files only."),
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
            group.setSpacing(8)
            group.setContentsMargins(0, 0, 0, 10)
            group.addLayout(row)
            group.addWidget(QLabel(helper))
            if key == "assets":
                self.hd_interface = QCheckBox("Enable HD interface and D-Mod features (recommended)")
                self.hd_interface.setEnabled(False)
                self.hd_status = QLabel("Optional files are staged for RC3. The in-game interface is unchanged.")
                self.hd_status.setWordWrap(True)
                group.addWidget(self.hd_interface)
                group.addWidget(self.hd_status)
                field.textChanged.connect(self.reset_hd)
                field.editingFinished.connect(self.detect_hd)
            if key in ("icon", "background"):
                preview = QLabel("No image selected")
                preview.setFixedHeight(76)
                preview.hide()
                self.previews[key] = preview
                group.addWidget(preview)
                field.textChanged.connect(lambda _, k=key: self.preview(k))
            form.addWidget(QLabel("<b>"+label+"</b>"))
            form.addLayout(group)
            self.fields[key] = field
            self.browse.append(button)
        settings.addWidget(QLabel("Supported image formats: PNG, JPG, JPEG and WebP."))
        settings.addWidget(QLabel("Background automatically converted to 3840 × 2160 BC7 DDS."))
        self.compress = QCheckBox("Compress game assets (recommended)")
        self.compress.setChecked(True)
        settings.addWidget(self.compress)
        helper = QLabel("Reduces package size and makes FTP transfers considerably faster. Game assets are automatically extracted on first launch.")
        helper.setWordWrap(True)
        settings.addWidget(helper)
        ftp = QGroupBox("Console Connection & Storage")
        ftp.setStyleSheet("QGroupBox { border: 1px solid #343e4e; border-radius: 10px; margin-top: 14px; padding: 18px 12px 12px; } QGroupBox::title { left: 12px; color: #e8edf5; } QComboBox { background: #121826; border: 1px solid #343e4e; border-radius: 8px; padding: 10px; }")
        ftp_form = QFormLayout(ftp)
        ftp_form.setVerticalSpacing(14)
        intro = QLabel("Start ftpsrv on your PS5, connect, and select a storage target.")
        intro.setWordWrap(True)
        ftp_form.addRow(intro)
        self.auto_ftp = QCheckBox("Automatically transfer to PS5 after building")
        self.auto_ftp.setToolTip("Transfer to the selected storage target; close the game before transferring.")
        self.auto_ftp.setEnabled(True)
        self.ftp_host = QLineEdit()
        self.ftp_host.setPlaceholderText("192.0.2.10")
        self.ftp_port = QSpinBox()
        self.ftp_port.setRange(1, 65535)
        self.ftp_port.setValue(2121)
        network = QHBoxLayout()
        for label, widget, stretch in (("PS5 Local IP", self.ftp_host, 3), ("FTP port", self.ftp_port, 1)):
            column = QVBoxLayout()
            column.setSpacing(8)
            column.addWidget(QLabel(label))
            column.addWidget(widget)
            network.addLayout(column, stretch)
        ftp_form.addRow(network)
        ftp_form.addRow(QLabel("PS5 Storage Target"))
        storage = QHBoxLayout()
        self.storage = QComboBox()
        self.storage.addItem("Internal SSD (/data)", "/data")
        self.storage.addItem("M.2 NVMe (/mnt/ext1)", "/mnt/ext1")
        for mount in STORAGES[2:]:
            self.storage.addItem(f"USB {mount[-1]} ({mount})", mount)
        storage.addWidget(self.storage, 3)
        self.ftp_test = QPushButton("Connect to PS5")
        self.ftp_test.clicked.connect(self.test_ftp)
        storage.addWidget(self.ftp_test, 1)
        ftp_form.addRow(storage)
        self.app_format = QComboBox()
        self.app_format.addItem("Directory installation", "directory")
        self.app_format.addItem("FFPKG installation", "ffpkg")
        ftp_form.addRow("Application format", self.app_format)
        ftp_form.addRow(self.auto_ftp)
        note = QLabel("Build and transfer use the selected storage. Connect the device and close FreeDink before deploying. Existing saves are not migrated.")
        note.setWordWrap(True)
        ftp_form.addRow(note)
        self.pending_deployment = None
        settings.addWidget(ftp)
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
    def start_worker(self, args):
        if getattr(sys, 'frozen', False):
            self.process.start(sys.executable, ['--worker', Path(args[1]).stem, *args[2:]])
        else:
            self.process.start(sys.executable, args)

    def deploy(self):
        output, host, port, storage = self.pending_deployment
        self.busy(True)
        self.progress.setRange(0, 0)
        self.task = "deploy"
        self.start_worker(["-u", str(Path(__file__).with_name("ftp_deploy.py")), "--output", output, "--host", host, "--port", str(port), "--storage", storage])

    def test_ftp(self):
        host = self.ftp_host.text().strip()
        if not host:
            QMessageBox.warning(self, "Missing IP address", "Enter your PS5 IP address.")
            return
        self.log.appendPlainText("Testing FTP connection (read-only)...")
        self.busy(True)
        self.task = "ftp"
        self.start_worker(["-u", str(Path(__file__).with_name("ftp_test.py")), host, str(self.ftp_port.value()), self.storage.currentData()])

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
            if key == "assets":
                self.detect_hd()

    def reset_hd(self):
        self.hd_interface.setChecked(False)
        self.hd_interface.setEnabled(False)
        self.hd_status.setText("Choose a full installation to check for HD interface files.")

    def detect_hd(self):
        selected = self.fields["assets"].text().strip()
        if not selected:
            self.reset_hd()
            return
        try:
            campaign = hd_resources.campaign_path(selected)
            found = hd_resources.discover(selected, campaign)
        except (OSError, ValueError) as exc:
            self.reset_hd()
            self.hd_status.setText(f"HD detection unavailable. {exc}")
            return
        self.hd_interface.setEnabled(bool(found))
        if found:
            self.hd_interface.setChecked(True)
            self.hd_status.setText(
                f"Found {len(found)} of {len(hd_resources.FILES)} HD interface files. "
                "HD interface and D-Mod features are available.")
        else:
            self.hd_interface.setChecked(False)
            self.hd_status.setText("Campaign only. No supported HD interface files detected.")

    def preview(self, key):
        pix = QPixmap(self.fields[key].text())
        label = self.previews[key]
        if pix.isNull():
            label.hide()
            label.setText("No valid image selected")
        else:
            label.show()
            label.setPixmap(pix.scaled(220, 76, Qt.AspectRatioMode.KeepAspectRatio, Qt.TransformationMode.SmoothTransformation))
    def busy(self, value):
        for widget in [self.start, self.compress, self.ftp_host, self.ftp_port, self.storage, self.app_format, self.ftp_test, *self.fields.values(), *self.browse]:
            widget.setEnabled(not value)
        self.auto_ftp.setEnabled(not value)
        if value:
            self.hd_interface.setEnabled(False)
        else:
            self.detect_hd()
    def run(self):
        if any(not f.text().strip() for f in self.fields.values()):
            QMessageBox.warning(self, "Missing path", "Select all required files and directories.")
            return
        try:
            selected = self.fields["assets"].text()
            campaign = hd_resources.campaign_path(selected)
            _, _, warnings = inspect(campaign)
            if self.hd_interface.isChecked() and not hd_resources.discover(selected, campaign):
                raise ValueError("HD interface files are unavailable. Check the installation folder.")
        except (OSError, ValueError) as exc:
            QMessageBox.warning(self, "Invalid game assets", str(exc))
            return
        if warnings and QMessageBox.question(self, "Missing sound data assets", "\n".join(warnings)+"\nBuild anyway?") != QMessageBox.StandardButton.Yes:
            return
        args = ["-u", str(Path(__file__).with_name("workflow.py")), "--storage", self.storage.currentData(), "--format", self.app_format.currentData()]
        for key, field in self.fields.items():
            args += ["--"+key, field.text()]
        if self.hd_interface.isChecked():
            args.append("--hd-interface")
        if not self.compress.isChecked():
            args.append("--uncompressed")
        if warnings:
            args.append("--allow-missing-audio")
        if self.auto_ftp.isChecked() and not self.ftp_host.text().strip():
            QMessageBox.warning(self, "Missing IP address", "Enter your PS5 IP address.")
            return
        self.pending_deployment = None
        self.log.clear()
        self.progress.setRange(0, 0)
        self.busy(True)
        self.task = "build"
        self.start_worker(args)
    def read(self):
        self.log.insertPlainText(bytes(self.process.readAllStandardOutput()).decode("utf-8", errors="replace"))
        self.log.ensureCursorVisible()
    def finished(self, code, status):
        self.read()
        if getattr(self, "task", "") == "ftp":
            self.busy(False)
            self.log.appendPlainText("FTP connection test passed." if code == 0 else "FTP connection test failed.")
            return
        success = code == 0 and status == QProcess.ExitStatus.NormalExit
        if self.task == "build" and success and self.auto_ftp.isChecked():
            self.pending_deployment = (str(Path(self.fields["output"].text()).expanduser().resolve()), self.ftp_host.text().strip(), self.ftp_port.value(), self.storage.currentData())
            self.deploy()
            return
        if self.task == "deploy":
            if success:
                self.pending_deployment = None
            self.log.appendPlainText("Deployment completed." if success else "Deployment failed. Local output retained; build again after resolving the error.")
            self.progress.setRange(0, 100)
            self.progress.setValue(100 if success else 0)
            self.busy(False)
            return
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
