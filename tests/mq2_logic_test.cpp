
#include <cassert>
#include <string>
#include <vector>
using byte = unsigned char;
constexpr int A0 = 14;
unsigned long clockMs = 0;
int inputValue = 0;
unsigned long millis() { return clockMs; }
int analogRead(int pin) { assert(pin == A0); return inputValue; }
struct FakeSerial {
    std::vector<std::string> lines;
    void begin(int baud) { assert(baud == 9600); }
    std::string pending;
    std::string incoming;
    int available() { return static_cast<int>(incoming.size()); }
    char read() { char c = incoming.front(); incoming.erase(0, 1); return c; }
    void print(const char *s) { pending += s; }
    void print(int n) { pending += std::to_string(n); }
    void println(int n) { lines.emplace_back(pending + std::to_string(n)); pending.clear(); }
    void println(const char *s) { lines.emplace_back(pending + s); pending.clear(); }
} Serial;
#include "../Arduino/DetectionFumeeGaz/DetectionFumeeGaz.ino"
int main() {
    setup();
    Serial.incoming = "MQ2:TEST:42\n";
    loop();
    assert(!Serial.lines.empty() && Serial.lines.back() == "MQ2:TEST_OK:42");
    assert(!alerte);
    inputValue = 500;
    for (int i = 0; i < 149; ++i) { clockMs += 200; loop(); }
    assert(!alerte);
    for (int i = 0; i < 4; ++i) { clockMs += 200; loop(); }
    assert(alerte);
    inputValue = 375;
    for (int i = 0; i < 4; ++i) { clockMs += 200; loop(); }
    assert(alerte);
    inputValue = 300;
    for (int i = 0; i < 3; ++i) { clockMs += 200; loop(); }
    assert(!alerte);
    bool sawAlert = false, sawClearAfter = false;
    for (const auto &line : Serial.lines) {
        if (line == "MQ2:ALERT") sawAlert = true;
        if (sawAlert && line == "MQ2:CLEAR") sawClearAfter = true;
    }
    assert(sawAlert && sawClearAfter);
}
