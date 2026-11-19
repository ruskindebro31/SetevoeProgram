# Лабораторная работа №1 (СЕТП), вариант 10
# Сборка всех трёх уровней

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra

.PHONY: all clean

all: lab1_basic lab1_medium lab1_advanced

lab1_basic: basic/lab1_basic.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

lab1_medium: medium/lab1_medium.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

lab1_advanced: advanced/lab1_advanced.cpp
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f lab1_basic lab1_medium lab1_advanced
