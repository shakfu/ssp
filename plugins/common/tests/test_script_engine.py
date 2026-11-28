"""ssp::engine::ScriptEngine alone (script_engine_test.cpp)."""

import shutil
import subprocess
from pathlib import Path

import pytest

HERE = Path(__file__).resolve().parent
COMMON = HERE.parent


def test_script_engine(tmp_path):
    cxx = shutil.which("clang++") or shutil.which("c++")
    if cxx is None:
        pytest.skip("no host C++ compiler")
    subprocess.run([cxx, "-std=c++17", "-O1", "-Wall", "-pthread", f"-I{COMMON}", HERE / "script_engine_test.cpp",
                    COMMON / "engine" / "ScriptEngine.cpp", "-o", tmp_path / "script_engine_test"], check=True)
    r = subprocess.run([tmp_path / "script_engine_test"], capture_output=True, text=True, timeout=60)
    assert r.returncode == 0, r.stdout + r.stderr
    assert "all passed" in r.stdout
