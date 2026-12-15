import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import backend
import workflow


class DiagnosticBuildTests(unittest.TestCase):
    def test_backend_explicit_trace_opt_in_and_default_off(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            for requested in (False, True):
                with self.subTest(requested=requested):
                    calls = []

                    def fake_run(command, *, env, check):
                        calls.append(env.copy())
                        if command[1].endswith("package.sh"):
                            (Path(env["FREEDINK_DIST_DIR"]) / "PPSA89215").mkdir(parents=True)

                    with patch.object(backend, "preflight"), patch.object(
                            backend.subprocess, "run", side_effect=fake_run):
                        kwargs = {"heart_trace": True} if requested else {}
                        backend.build(root, root, root, root / str(requested), 1,
                                      build_env={"FREEDINK_HEART_TRACE": "ON"}, **kwargs)
                    expected = "ON" if requested else "OFF"
                    self.assertEqual(len(calls), 2)
                    self.assertTrue(all(e["FREEDINK_HEART_TRACE"] == expected for e in calls))

    def test_workflow_passes_trace_to_backend(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "assets"
            source.mkdir()

            def fake_package(assets, output, *args):
                output.mkdir(parents=True)

            for requested in (False, True):
                with self.subTest(requested=requested), patch.object(
                        workflow, "package", side_effect=fake_package), patch.object(
                        workflow, "prepare"), patch.object(workflow, "convert"), patch.object(
                        workflow, "provision_llvm", return_value={}), patch.object(
                        workflow, "provision_sdk"), patch.object(workflow, "provision_native"), patch.object(
                        workflow, "build") as build:
                    kwargs = {"heart_trace": True} if requested else {}
                    workflow.run(source, root / "icon", root / "background",
                                 root / str(requested), **kwargs)
                    self.assertEqual(build.call_args.kwargs["heart_trace"], requested)
