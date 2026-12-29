#pragma once

#include <algorithm>
#include <string>
#include <utility>

#include "creature.hpp"

class Ranged : public Creature {
public:
    Ranged(std::string name, char symbol, int health, Kind kind, int mana)
        : Creature(std::move(name), symbol, health, kind), mana_(mana), max_mana_(mana) {}

    int range() const override { return 3; }
    bool can_attack() const override { return mana_ >= 15; }
    void rest() override { mana_ = std::min(max_mana_, mana_ + 5); }

protected:
    int mana_;
    int max_mana_;
};

class Mage final : public Ranged {
public:
    explicit Mage(Kind kind = Kind::playable) : Ranged("Mage", 'M', 70, kind, 100) {}
    int attack() override { mana_ -= 15; return 14; }
    std::string weapon() const override { return "fireball from the wand"; }
};
