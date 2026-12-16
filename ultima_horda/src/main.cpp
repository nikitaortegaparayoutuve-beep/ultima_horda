#include "game.hpp"

int main(int argc, char** argv) {
    bool autotest = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--autotest") autotest = true;
    }

    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    sf::RenderWindow window(sf::VideoMode(desktop.size), "ULTIMA HORDA",
                            sf::Style::Default, sf::State::Windowed);

    Game game(window, autotest);
    return game.run();
}
