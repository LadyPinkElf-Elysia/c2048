from setuptools import Extension, setup
from Cython.Build import cythonize

sources = [
    "c2048/c2048.pyx",
    "native/engine/constants.c",
    "native/engine/linked_list.c",
    "native/engine/matrix_state.c",
    "native/engine/history.c",
    "native/engine/tile.c",
    "native/engine/logic.c",
    "native/engine/matrix.c",
    "native/engine/game.c",
]

extension = Extension(
    "c2048.c2048",
    sources=sources,
    include_dirs=["native/api"],
)

setup(
    name="c2048",
    version="0.1.0",
    packages=["c2048"],
    ext_modules=cythonize(
        [extension],
        compiler_directives={"language_level": "3"},
    ),
)
