#include <QGuiApplication>
#include <catch2/catch_session.hpp>

int main(int argc, char *argv[]) {
    QGuiApplication app{argc, argv};
    app.setQuitOnLastWindowClosed(false);
    return Catch::Session().run(argc, argv);
}
