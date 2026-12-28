#pragma once

#include <algorithm>
#include <string>
#include <utility>

#include "gameobject.hpp"

enum class Kind { playable, monster };

class Creature : public GameObject {
public:
    Creature(std::string name, char symbol, int health, Kind kind)
        : GameObject(std::move(name), symbol),
          health_(health), max_health_(health), kind_(kind) {}

    bool playable() const { return kind_ == Kind::playable; }
    bool blocks() const override { return true; }

    int health() const { return health_; }
    bool alive() const { return health_ > 0; }
    void take_damage(int amount) { health_ = std::max(0, health_ - amount); }
    void heal(int amount) { health_ = std::min(max_health_, health_ + amount); }

    virtual int stealth() const { return 0; }

    virtual int range() const = 0;
    virtual bool can_attack() const = 0;
    virtual int attack() = 0;
    virtual std::string weapon() const = 0;
    virtual void rest() = 0;

private:
    int health_;
    int max_health_;
    Kind kind_;
};
