#pragma once

#include <algorithm>
#include <string>
#include <utility>

#include "creature.hpp"

class Melee : public Creature {
public:
    Melee(std::string name, char symbol, int health, Kind kind, int energy)
        : Creature(std::move(name), symbol, health, kind), energy_(energy), max_energy_(energy) {}

    int range() const override { return 1; }
    bool can_attack() const override { return energy_ >= 10; }
    void rest() override { energy_ = std::min(max_energy_, energy_ + 5); }

protected:
    int energy_;
    int max_energy_;
};

class Warrior final : public Melee {
public:
    Warrior() : Melee("Warrior", 'W', 100, Kind::playable, 100) {}
    int attack() override { energy_ -= 10; return 14; }
    std::string weapon() const override { return "sword"; }
};

class Goblin final : public Melee {
public:
    Goblin() : Melee("Goblin", 'G', 30, Kind::monster, 40) {}
    int attack() override { energy_ -= 10; return 6; }
    std::string weapon() const override { return "club"; }
};

class Rogue final : public Melee {
public:
    explicit Rogue(Kind kind = Kind::playable) : Melee("Rogue", 'R', 80, kind, 100) {}
    int stealth() const override { return 2; }
    int attack() override { energy_ -= 10; return 13; }
    std::string weapon() const override { return "knife"; }
};
