#include <iostream>

namespace workbench {
extern "C" {
unsigned addNode(unsigned id, unsigned mask);
unsigned addLink(unsigned from, unsigned to);
void arrange();
unsigned change(unsigned op, unsigned value, unsigned grants);
unsigned activeId(unsigned key);
unsigned navigate(unsigned level);
unsigned positionCamera(int x, int y, int zoom);
int coordinate(unsigned id, unsigned axis);
void resize(int width, int height);
unsigned paint(unsigned id, int x, int y);
int bound(unsigned field);
unsigned hit(int x, int y);
}

/// @brief Draw the overview and inspect an isolated leaf.
/// @details Print picked identifiers and frame bounds for comparison with the browser host.
void trace()
{
    addNode(1, 1);
    addNode(2, 2);
    addNode(3, 4);
    addNode(4, 2);
    addLink(1, 2);
    addLink(2, 3);
    arrange();
    resize(800, 600);
    positionCamera(20, 30, 1);
    paint(1, coordinate(1, 0), coordinate(1, 1));
    std::cout << hit(20, 30) << ' ' << hit(220, 30) << ' ';
    navigate(2);
    resize(420, 200);
    positionCamera(-460, 12, 2);
    paint(2, coordinate(2, 0), coordinate(2, 1));
    change(1, hit(40, 40), 1);
    std::cout << activeId(1) << ' ' << bound(0) << ' ' << bound(3) << ' ';
    change(4, 2, 4);
    navigate(4);
    resize(200, 100);
    paint(3, 0, 0);
    std::cout << hit(10, 10) << ' ';
    navigate(0);
    navigate(0);
    std::cout << activeId(1) << ' ' << activeId(4) << ' ' << coordinate(0, 0) << ' ' << coordinate(0, 1) << ' ';
    change(1, 4, 1);
    std::cout << activeId(1) << '\n';
}
}
/// @brief Execute native rendering checks.
/// @details No window or graphics device is required.
/// @return Process status.
int main()
{
    workbench::trace();
    return 0;
}
