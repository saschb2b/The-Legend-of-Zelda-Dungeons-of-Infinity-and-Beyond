#include "app/app.h"
#include "system/program.h"

int main(int count, char** arguments) {
    static beyond::App app;  // the browser goes on with it after main() has ended
    const int code = app.start(count, arguments);
    return code == beyond::App::kGoesOn ? beyond::run(app) : code;
}
