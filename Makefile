TARGET := builds/everything

CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -pthread -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
            -MMD -MP -I. -Isrc -Iexternal -Iexternal/imgui
LIBS := -lGL -lglfw -ldl -lpthread

SRC := $(shell find src -name '*.cpp') $(wildcard external/imgui/*.cpp)
OBJ := $(patsubst %.cpp,build/obj/%.o,$(SRC))
DEP := $(OBJ:.o=.d)

TEST_TARGET := build/tests/everything-tests
TEST_SRC := tests/test_main.cpp \
            src/core/Config.cpp \
            src/platform/Platform.cpp \
            src/search/Query.cpp \
            src/search/QueryParser.cpp \
            src/search/Matcher.cpp \
            src/search/SearchEngine.cpp \
            src/index/IndexDatabase.cpp \
            src/index/VolumeScanner.cpp
TEST_OBJ := $(patsubst %.cpp,build/test-obj/%.o,$(TEST_SRC))
TEST_DEP := $(TEST_OBJ:.o=.d)
TEST_LIBS := -lpthread

$(TARGET): $(OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJ) -o $@ $(LIBS)

build/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TEST_TARGET): $(TEST_OBJ)
	@mkdir -p $(dir $@)
	$(CXX) $(TEST_OBJ) -o $@ $(TEST_LIBS)

build/test-obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -rf build objs $(TARGET)

run: $(TARGET)
	./$(TARGET)

-include $(DEP) $(TEST_DEP)

.PHONY: clean run test
