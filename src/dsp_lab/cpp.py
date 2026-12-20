"""Locate the optional portable C++17 headers and CMake package in any installation."""
from pathlib import Path


def get_include() -> Path:
    """Return the directory to pass to a C++ compiler's -I option."""
    return Path(__file__).with_name('include')


def cmake_dir() -> Path:
    """Return the directory to pass as -DDSPLab_DIR=... to CMake."""
    return Path(__file__).with_name('cmake')
