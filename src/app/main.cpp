// Keymist application entry point.
//
// Startup is delegated to keymist::Application so that main() stays a thin
// boundary between the process and the Qt application object.

#include "application/Application.h"

int main(int argc, char *argv[])
{
    keymist::Application app(argc, argv);
    return app.run();
}
