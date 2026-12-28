#pragma once

#include "gameobject.hpp"

class Wall final : public GameObject {
public:
    Wall() : GameObject("Wall", '#') {}
    bool blocks() const override { return true; }
};
