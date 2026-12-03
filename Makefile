.PHONY: all test clean

all:
	python3 build.py

test: all
	python3 tests/test_programs.py

clean:
	python3 build.py --clean
