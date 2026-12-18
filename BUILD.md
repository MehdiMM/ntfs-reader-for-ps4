# Build on Windows

1. Extract the OpenOrbis v0.5.4 release so the toolchain is at `OpenOrbis/PS4Toolchain`.
2. Install Zig with `python -m pip install --target compiler ziglang==0.13.0`.
3. Install a .NET runtime and create `../outputs/v1.02`.
4. Run `python build.py` and `python package.py` from the repository root.

The package is written to `../outputs/v1.02/Port-NTFS-1.02.pkg`.
