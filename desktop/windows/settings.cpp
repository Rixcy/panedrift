#include "app.hpp"

namespace {
constexpr wchar_t registry[] = L"Software\\Panedrift", value[] = L"Settings";
constexpr DWORD limit = 1024 * 1024;
} // namespace

pd::Settings loadSettings() {
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, registry, value, RRF_RT_REG_BINARY, nullptr, nullptr, &size) ||
        !size || size > limit) return {};
    std::string data(size, '\0');
    if (RegGetValueW(HKEY_CURRENT_USER, registry, value, RRF_RT_REG_BINARY, nullptr, data.data(), &size)) return {};
    data.resize(size);
    return pd::Settings::decode(data).value_or(pd::Settings{});
}

bool storeSettings(const pd::Settings& settings) {
    const auto encoded = settings.encode();
    return encoded.size() <= limit &&
           RegSetKeyValueW(HKEY_CURRENT_USER, registry, value, REG_BINARY, encoded.data(),
                           static_cast<DWORD>(encoded.size())) == ERROR_SUCCESS;
}
