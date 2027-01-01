CXX = g++
CXXFLAGS = -O3 -std=c++17 -MMD -MP $(shell pkg-config --cflags sdl2)
LDFLAGS = $(shell pkg-config --libs sdl2) -lGL -ldl
SRC = native_app.cpp world.cpp atlas.cpp ground_backend.cpp biomes.cpp hand.cpp trees.cpp blocks.cpp plants.cpp workbench.cpp chest.cpp settlements.cpp map.cpp farming.cpp npc.cpp weapons.cpp delivery.cpp horse.cpp pigeon.cpp ship.cpp stones.cpp foliage.cpp research.cpp research_ui.cpp market.cpp camp_template.cpp gl_scene.cpp music.cpp
OBJ = $(SRC:.cpp=.o)

blockproject_native: $(OBJ)
	$(CXX) $(OBJ) -o $@ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(OBJ:.o=.d)
