# GeoDrone Challenge
#
#   mingw32-make            compila los 5 programas en bin/
#   mingw32-make pruebas    compila y corre las pruebas
#   mingw32-make datasets   regenera el lote de datasets
#   mingw32-make juez       corre el juez sobre todos los datasets
#
# Sin make, en Windows: .\compilar.bat

CXX      = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Isrc

ifeq ($(OS),Windows_NT)
  EXE    = .exe
  # -static: el .exe no necesita las DLL de MinGW.  -lpsapi: para medir la memoria
  LIBS   = -static -lpsapi
else
  EXE    =
  LIBS   =
endif

HEADERS = $(wildcard src/*.hpp)

all: bin/gen$(EXE) bin/solve$(EXE) bin/judge$(EXE) bin/pruebas$(EXE) bin/menu$(EXE)

# cada programa es un solo .cpp que incluye los .hpp que necesita
bin/%$(EXE): apps/%.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $< $(LIBS)

pruebas: bin/pruebas$(EXE)
	bin/pruebas$(EXE) datasets

datasets: bin/gen$(EXE)
	bin/gen$(EXE) --lote datasets

juez: bin/judge$(EXE) bin/solve$(EXE)
	bin/judge$(EXE) --datasets datasets --salida resultados

.PHONY: all pruebas datasets juez
