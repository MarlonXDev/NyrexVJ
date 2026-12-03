#include "bridge_options.hpp"

#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace linkbridge {

namespace {

bool readInteger(const std::string& text, long minimum, long maximum, long& out) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const long value = std::strtol(text.c_str(), &end, 10);
    if (errno != 0 || end == nullptr || *end != '\0' || value < minimum || value > maximum) {
        return false;
    }
    out = value;
    return true;
}

bool readNumber(const std::string& text, double minimum, double maximum, double& out) {
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const double value = std::strtod(text.c_str(), &end);
    if (errno != 0 || end == nullptr || *end != '\0' || !std::isfinite(value) || value < minimum || value > maximum) {
        return false;
    }
    out = value;
    return true;
}

}

bool parseOptions(const std::vector<std::string>& arguments, BridgeOptions& out, std::string& error) {
    out = BridgeOptions{};
    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string& argument = arguments[i];
        std::string name = argument;
        std::string value;
        bool hasValue = false;
        const std::size_t equals = argument.find('=');
        if (argument.rfind("--", 0) == 0 && equals != std::string::npos) {
            name = argument.substr(0, equals);
            value = argument.substr(equals + 1);
            hasValue = true;
        }
        auto take = [&](const char* option) -> bool {
            if (!hasValue) {
                if (i + 1 >= arguments.size()) {
                    error = std::string("The option ") + option + " needs a value";
                    return false;
                }
                value = arguments[++i];
            }
            return true;
        };
        long integer = 0;
        if (name == "--port") {
            if (!take("--port")) {
                return false;
            }
            if (!readInteger(value, 1024, 65535, integer)) {
                error = "The port must be a whole number from 1024 to 65535";
                return false;
            }
            out.port = static_cast<int>(integer);
        } else if (name == "--quantum") {
            if (!take("--quantum")) {
                return false;
            }
            if (!readInteger(value, 1, 16, integer)) {
                error = "The quantum must be a whole number from 1 to 16";
                return false;
            }
            out.quantum = static_cast<int>(integer);
        } else if (name == "--tempo") {
            if (!take("--tempo")) {
                return false;
            }
            if (!readNumber(value, 20.0, 999.0, out.tempo)) {
                error = "The tempo must be a number from 20 to 999";
                return false;
            }
        } else if (name == "--allow-tempo" && !hasValue) {
            out.allowTempo = true;
        } else if (name == "--start-stop" && !hasValue) {
            out.startStop = true;
        } else if (name == "--quiet" && !hasValue) {
            out.quiet = true;
        } else if (name == "--help" || name == "-h") {
            out.help = true;
        } else if (name == "--version") {
            out.version = true;
        } else if (name == "--license") {
            out.license = true;
        } else {
            error = "Unknown option: " + argument;
            return false;
        }
    }
    return true;
}

std::string usageText() {
    return "Usage: nyrexvj-link-bridge [options]\n"
           "\n"
           "Joins an Ableton Link session and passes tempo, beat and play state to the\n"
           "NyrexVJ Link bridge plugin over a connection on 127.0.0.1.\n"
           "\n"
           "  --port N        TCP port on 127.0.0.1 (default 20812, 1024 to 65535)\n"
           "  --quantum N     beats per bar until NyrexVJ says otherwise (default 4, 1 to 16)\n"
           "  --tempo BPM     tempo if this program starts a new session (default 120)\n"
           "  --allow-tempo   let NyrexVJ change the tempo of the Link session (off by default)\n"
           "  --start-stop    take part in Link start/stop sync and let NyrexVJ start and stop the\n"
           "                  session (off by default)\n"
           "  --quiet         print only errors\n"
           "  --version       print the version and exit\n"
           "  --license       print the licence notice and exit\n"
           "  --help          print this text and exit\n"
           "\n"
           "Nothing is sent to the Link session unless --allow-tempo or --start-stop is given.\n";
}

}
