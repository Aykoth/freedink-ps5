# SPDX-License-Identifier: GPL-3.0-or-later
"""The window of the FreeDink HD art tool. The work runs in a second process, so that it can be stopped at any time."""
import multiprocessing, os, re, signal, subprocess, sys
from pathlib import Path
import freedink_hd_art as art

STYLE = """
QWidget { background: #121826; color: #e8edf5; font-size: 14px; } QLabel { background: transparent; }
QLineEdit, QSpinBox, QPlainTextEdit, QListWidget { background: #121826; border: 1px solid #343e4e; border-radius: 8px; padding: 8px; selection-background-color: #376ba3; }
QPushButton { background: #151d2b; border: 1px solid #343e4e; border-radius: 8px; padding: 10px; } QPushButton:hover { background: #233248; border-color: #77a9e6; }
QPushButton:disabled, QListWidget:disabled { color: #788393; }
QListWidget::indicator { width: 15px; height: 15px; border: 1px solid #77a9e6; border-radius: 4px; } QListWidget::indicator:checked { background: #4fa873; }
QPushButton#start { background: #28563d; color: white; font-weight: bold; } QPushButton#start:disabled { background: #39424f; }
QProgressBar { border: 1px solid #343e4e; border-radius: 5px; text-align: center; } QProgressBar::chunk { background: #397b57; border-radius: 4px; }"""

def worker(args):
    """--worker art ARGS | --worker send HOST PORT FILES"""
    if sys.stdout is None or sys.stderr is None:                               # a Windows program without a console: take the window's pipes
        import ctypes, msvcrt
        k = ctypes.windll.kernel32; k.GetStdHandle.restype = ctypes.c_void_p
        for name, number in (("stdout", -11), ("stderr", -12)):
            h = k.GetStdHandle(number)
            setattr(sys, name, os.fdopen(msvcrt.open_osfhandle(h, os.O_WRONLY), "w", encoding="utf-8", errors="replace", buffering=1) if h not in (None, 0, ctypes.c_void_p(-1).value) else open(os.devnull, "w"))
    else:
        for f in (sys.stdout, sys.stderr): f.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)
    if os.name != "nt" and os.getpgrp() != os.getpid(): os.setsid()                                            # so that Stop reaches the AI program too
    if args[0] == "art": return art.command(args[1:])
    import send_to_ps5
    try: send_to_ps5.send(args[1], int(args[2]), args[3:], lambda t: print(t, flush=True)); return 0
    except Exception as e: print(f"Sending failed: {e}", flush=True); return 1

def show():
    from PyQt6.QtCore import QProcess, QSettings, Qt
    from PyQt6.QtWidgets import (QApplication, QFileDialog, QFormLayout, QHBoxLayout, QLabel, QLineEdit, QListWidget, QListWidgetItem, QMessageBox,
        QPlainTextEdit, QProgressBar, QPushButton, QSpinBox, QVBoxLayout, QWidget)
    class Window(QWidget):
        def __init__(self):
            super().__init__(); self.setWindowTitle("FreeDink HD Art " + art.VERSION); self.resize(760, 860); self.setStyleSheet(STYLE); self.task = None; self.stopped = False
            self.keep = QSettings("FreeDink", "HDArt"); v = QVBoxLayout(self); v.setContentsMargins(18, 18, 18, 18); v.setSpacing(10)
            v.addWidget(QLabel("<b style='font-size:20px'>FreeDink HD Art</b><br>Makes the enhanced graphics for FreeDink on PS5 from your own game files."))
            self.game = self.path(v, "Dink Smallwood HD folder", "The folder where Dink Smallwood HD is installed, or the one made by FreeDink PS5 Setup", lambda: self.folder(self.game))
            self.found = QLabel(""); self.found.setWordWrap(True); v.addWidget(self.found)
            v.addWidget(QLabel("<b>What to enhance</b>")); self.list = QListWidget(); v.addWidget(self.list, 2)
            row = QHBoxLayout(); v.addLayout(row); self.add_file = QPushButton("Add an add-on file (.dmod)…"); self.add_folder = QPushButton("Add an add-on folder…"); row.addWidget(self.add_file); row.addWidget(self.add_folder)
            self.out = self.path(v, "Save the graphics in", "A folder with enough free space (main game: about 4 GB while working)", lambda: self.folder(self.out))
            self.bar = QProgressBar(); self.bar.setRange(0, 100); self.bar.setValue(0); v.addWidget(self.bar); self.log = QPlainTextEdit(); self.log.setReadOnly(True); self.log.setMaximumBlockCount(5000); v.addWidget(self.log, 2)
            row = QHBoxLayout(); v.addLayout(row); self.go = QPushButton("Start"); self.go.setObjectName("start"); self.halt = QPushButton("Stop"); row.addWidget(self.go, 3); row.addWidget(self.halt, 1)
            v.addWidget(QLabel("<b>Send to the PS5</b> (close FreeDink there and start ftpsrv)")); row = QHBoxLayout(); v.addLayout(row)
            self.host = QLineEdit(self.keep.value("host", "")); self.host.setPlaceholderText("PS5 IP address"); self.port = QSpinBox(); self.port.setRange(1, 65535); self.port.setValue(2121); self.send = QPushButton("Send finished files"); row.addWidget(self.host, 3); row.addWidget(self.port, 1); row.addWidget(self.send, 2)
            self.p = QProcess(self); self.p.setProcessChannelMode(QProcess.ProcessChannelMode.MergedChannels); self.p.readyReadStandardOutput.connect(self.read); self.p.finished.connect(self.finished); self.p.errorOccurred.connect(self.broken)
            self.add_file.clicked.connect(self.choose_file); self.add_folder.clicked.connect(self.choose_folder); self.go.clicked.connect(self.start); self.halt.clicked.connect(self.stop); self.send.clicked.connect(self.transfer); self.game.textChanged.connect(self.look)
            self.out.setText(self.keep.value("out", str(Path.home() / "FreeDink-HD-Art"))); self.game.setText(self.keep.value("game", "")); self.look(); self.busy(False)
        def path(self, v, title, hint, choose):
            v.addWidget(QLabel(f"<b>{title}</b>")); row = QHBoxLayout(); e = QLineEdit(); e.setPlaceholderText(hint); b = QPushButton("Browse…"); b.clicked.connect(choose); row.addWidget(e); row.addWidget(b); v.addLayout(row); e.button = b; return e
        def folder(self, field):
            d = QFileDialog.getExistingDirectory(self, "Choose a folder", field.text())
            if d: field.setText(d)
        def entry(self, text, value, on):
            i = QListWidgetItem(text); i.setData(Qt.ItemDataRole.UserRole, value); i.setFlags(i.flags() | Qt.ItemFlag.ItemIsUserCheckable); i.setCheckState(Qt.CheckState.Checked if on else Qt.CheckState.Unchecked); self.list.addItem(i)
        def look(self):
            self.list.clear(); self.ok = False
            if self.game.text().strip():
                try: s = art.Source(self.game.text().strip()); self.ok = True
                except (art.Stop, OSError) as e: self.found.setText(str(e))
                else:
                    self.found.setText("Game found" + (", with the HD menus." if s.menu else ". The HD menu pictures are not here; the menus stay as they are.")); self.entry("Main game (takes an hour or more)", "campaign", True); self.entry("Map, title and menus" if s.menu else "Map and title", "menus", True)
                    for n in s.mods: self.entry("Add-on: " + n, n, False)
            else: self.found.setText("")
            self.busy(self.task is not None)
        def choose_file(self):
            f, _ = QFileDialog.getOpenFileName(self, "Choose an add-on", "", "Dink add-ons (*.dmod *.zip);;All files (*)")
            if f: self.entry("Add-on: " + os.path.basename(f), f, True)
        def choose_folder(self):
            d = QFileDialog.getExistingDirectory(self, "Choose an add-on's folder")
            if d and art.is_game(d): self.entry("Add-on: " + os.path.basename(d), d, True)
            elif d: QMessageBox.warning(self, "Not an add-on", "This folder has no dink.dat and map.dat.")
        def busy(self, on):
            for w in (self.game, self.game.button, self.out, self.out.button, self.list, self.host, self.port, self.send): w.setEnabled(not on)
            for w in (self.go, self.add_file, self.add_folder): w.setEnabled(not on and self.ok)
            self.halt.setEnabled(on)
        def work(self, task, args):
            self.task = task; self.stopped = False; self.log.clear(); self.bar.setRange(0, 0); self.busy(True)
            own = ["--worker"] if getattr(sys, "frozen", False) else ["-u", os.path.abspath(__file__), "--worker"]; self.p.start(sys.executable, own + args)
        def start(self):
            what = [self.list.item(i).data(Qt.ItemDataRole.UserRole) for i in range(self.list.count()) if self.list.item(i).checkState() == Qt.CheckState.Checked]
            if not what or not self.out.text().strip(): QMessageBox.warning(self, "Nothing to do", "Choose what to enhance and where to save it."); return
            self.keep.setValue("game", self.game.text().strip()); self.keep.setValue("out", self.out.text().strip()); out = self.out.text().strip()
            self.work("art", ["art", "--out", os.path.join(out, "hd"), "--work", os.path.join(out, "unfinished"), "--", self.game.text().strip(), *what])
        def transfer(self):
            files = sorted(map(str, Path(self.out.text().strip(), "hd").glob("*.pak"))) if self.out.text().strip() else []
            if not files: QMessageBox.warning(self, "Nothing to send", "There are no finished graphics in the folder yet."); return
            if not self.host.text().strip(): QMessageBox.warning(self, "Missing IP address", "Enter the IP address of your PS5."); return
            if QMessageBox.question(self, "Send to the PS5", "These files go to the PS5; files of the same name there are replaced:\n" + "\n".join(map(os.path.basename, files))) != QMessageBox.StandardButton.Yes: return
            self.keep.setValue("host", self.host.text().strip()); self.work("send", ["send", self.host.text().strip(), str(self.port.value()), *files])
        def read(self):
            t = bytes(self.p.readAllStandardOutput()).decode("utf-8", "replace").replace("\r\n", "\n"); self.log.insertPlainText(t); self.log.ensureCursorVisible()
            for n, all_ in re.findall(r"^  (\d+) of (\d+)", t, re.M): self.bar.setRange(0, int(all_)); self.bar.setValue(int(n))
            for q in re.findall(r": (\d+)%$", t, re.M): self.bar.setRange(0, 100); self.bar.setValue(int(q))
        def stop(self):
            if self.task and self.p.processId():
                self.stopped = True; pid = self.p.processId()
                if os.name == "nt": subprocess.run(["taskkill", "/PID", str(pid), "/T", "/F"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **art.NO_WINDOW)
                else:
                    try: os.killpg(pid, signal.SIGKILL)
                    except OSError: self.p.kill()
        def finished(self, code, status):
            self.read(); good = code == 0 and status == QProcess.ExitStatus.NormalExit and not self.stopped; self.bar.setRange(0, 100); self.bar.setValue(100 if good else 0); art_ = self.task == "art"; self.task = None; self.busy(False)
            self.log.appendPlainText("Stopped. Start goes on from here." if self.stopped and art_ else "Stopped." if self.stopped else ("Done. Now send the files to the PS5, or copy the folder \"hd\" into \"freedink\" there." if art_ else "Done.") if good else "Not finished; see the message above.")
        def broken(self, e):
            if e == QProcess.ProcessError.FailedToStart: self.task = None; self.bar.setRange(0, 100); self.busy(False); self.log.appendPlainText(self.p.errorString())
        def closeEvent(self, event):
            if self.task and QMessageBox.question(self, "Still working", "Stop and close? Finished pictures are kept.") != QMessageBox.StandardButton.Yes: event.ignore(); return
            if self.task: self.stop(); self.p.waitForFinished(5000)
            event.accept()
    app = QApplication(sys.argv); w = Window(); w.show(); return app, w
if __name__ == "__main__":
    multiprocessing.freeze_support()
    if sys.argv[1:2] == ["--worker"]: sys.exit(worker(sys.argv[2:]))
    app, w = show(); sys.exit(app.exec())
