#pragma once

namespace el::ui {

class Interface
{
public:
    virtual ~Interface() = default;
    virtual void render() = 0;
};

} // namespace el::ui
