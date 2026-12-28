#pragma once

#include <string>
#include <utility>

struct Position {
    int x = 0;
    int y = 0;
};

class GameObject {
public:
    GameObject(std::string name, char symbol) : name_(std::move(name)), symbol_(symbol) {}
    virtual ~GameObject() = default;

    const std::string& name() const { return name_; }
    char symbol() const { return symbol_; }

    Position position() const { return position_; }
    void place(Position position) { position_ = position; }
    void move_by(int dx, int dy) { position_.x += dx; position_.y += dy; }
    void move_by(Position delta) { move_by(delta.x, delta.y); }

    virtual bool blocks() const { return false; }

private:
    std::string name_;
    char symbol_;
    Position position_;
};
