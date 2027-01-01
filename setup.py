from setuptools import Extension, setup
from Cython.Build import cythonize

sources = [
    "c2048/c2048.pyx",
    "src/constants.c",
    "src/linked_list.c",
    "src/matrix_state.c",
    "src/history.c",
    "src/tile.c",
    "src/logic.c",
    "src/matrix.c",
    "src/game.c",
]

extension = Extension(
    "c2048.c2048",
    sources=sources,
    include_dirs=["include"],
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
