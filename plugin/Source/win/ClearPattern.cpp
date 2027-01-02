// (being written)
#include "Clear.h"
namespace win::clear
{
struct PatStub : Screen { using Screen::Screen; };
std::unique_ptr<Screen> patternScreen(Window& w) { return std::make_unique<PatStub>(w); }
}
