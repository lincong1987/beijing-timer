#include "ui_motion.h"

#include <cstdlib>
#include <iostream>

using namespace beijing_clock;

int main() {
    int failures = 0;
    auto expect = [&](bool condition, const char* message) {
        if (!condition) {
            std::cerr << "FAILED: " << message << '\n';
            ++failures;
        }
    };

    MotionFrame frame{100, true};
    Transition toggle;
    expect(toggle.sample(frame, 1, 160) == 1 && !frame.running, "initial state appears immediately");
    expect(toggle.sample(frame, 0, 160) == 1 && frame.running, "toggle starts at previous position");
    frame = {180, true};
    const float halfway = toggle.sample(frame, 0, 160);
    expect(halfway > 0 && halfway < 0.5f && frame.running, "switch eases toward target");
    expect(toggle.sample(frame, 1, 160) == halfway, "reversing does not jump");
    frame = {220, true};
    expect(toggle.sample(frame, 1, 160) > halfway, "switch moves back");
    Transition resting;
    resting.sample(frame, 0, 130);
    expect(frame.running, "a resting control does not stop other animations");
    frame = {340, true};
    expect(toggle.sample(frame, 1, 160) == 1 && !frame.running, "timer stops at destination");

    Transition page;
    page.reset(0);
    expect(page.sample(frame, 1, 180) == 0 && frame.running, "explicit entrance starts at zero");
    frame = {360, false};
    expect(page.sample(frame, 1, 180) == 1 && !frame.running, "reduced motion finishes in-flight animation");
    expect(toggle.sample(frame, 0, 160) == 0 && !frame.running, "reduced motion skips new animation");
    frame = {400, true};
    expect(page.sample(frame, 1, 180) == 1 && !frame.running, "finished entrance is not replayed");
    page.reset(0);
    page.sample(frame, 1, 180);
    frame = {10000, true};
    expect(page.sample(frame, 1, 180) == 1 && !frame.running, "delayed paint catches up in one frame");
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
