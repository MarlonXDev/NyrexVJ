#include "core/qr_code.hpp"

#include "qrcodegen.hpp"

#include <algorithm>
#include <exception>

namespace nvj {

bool makeQrPicture(const std::string& text, int pixelSize, bool inverted, QrPicture& out, std::string& error) {
    out = QrPicture{};
    if (text.empty()) {
        error = "The text is empty";
        return false;
    }
    if (text.size() > kMaxQrText) {
        error = "The text is too long for a QR code";
        return false;
    }
    try {
        const qrcodegen::QrCode code = qrcodegen::QrCode::encodeText(text.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
        const int modules = code.getSize();
        const int border = 4;
        const int total = modules + border * 2;
        const int scale = std::max(1, std::clamp(pixelSize, 64, 4096) / total);
        const int size = total * scale;
        out.size = size;
        out.modules = modules;
        out.rgba.assign(static_cast<size_t>(size) * static_cast<size_t>(size) * 4u, 255);
        const std::uint8_t dark = inverted ? 255 : 0;
        const std::uint8_t light = inverted ? 0 : 255;
        for (int y = 0; y < size; ++y) {
            const int my = y / scale - border;
            for (int x = 0; x < size; ++x) {
                const int mx = x / scale - border;
                const bool on = mx >= 0 && my >= 0 && mx < modules && my < modules && code.getModule(mx, my);
                std::uint8_t* p = &out.rgba[(static_cast<size_t>(y) * static_cast<size_t>(size) + static_cast<size_t>(x)) * 4u];
                p[0] = p[1] = p[2] = on ? dark : light;
                p[3] = 255;
            }
        }
        return true;
    } catch (const std::exception&) {
        error = "The text is too long for a QR code";
        out = QrPicture{};
        return false;
    }
}

std::string qrFileName(const std::string& text) {
    std::string name;
    for (const char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            name += c;
        } else if (!name.empty() && name.back() != ' ') {
            name += ' ';
        }
        if (name.size() >= 40) {
            break;
        }
    }
    while (!name.empty() && name.back() == ' ') {
        name.pop_back();
    }
    return "QR " + (name.empty() ? std::string("code") : name) + ".png";
}

}
