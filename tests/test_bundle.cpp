#include <lv2/core/lv2.h>
#include <dlfcn.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>

static bool check(const LV2_Descriptor* d, const char* path, double rate)
{
    const LV2_Feature* features[] = {nullptr};
    LV2_Handle instance = d->instantiate(d, rate, path, features);
    if (!instance)
        return false;

    std::array<float, 256> input{}, left{}, right{};
    float controls[] = {1, 0, 440, .05f, 0, 100, .5f, 0, 1, 1, 1, 1, 0, .35f};
    d->connect_port(instance, 0, input.data());
    d->connect_port(instance, 1, input.data());
    d->connect_port(instance, 2, left.data());
    d->connect_port(instance, 3, right.data());
    for (unsigned i = 0; i < 14; ++i)
        d->connect_port(instance, i + 4, &controls[i]);

    input.fill(.25f);
    d->run(instance, input.size());
    bool ok = left == input && right == input;
    input.fill(0);
    for (int mode = 0; mode < 8; ++mode) {
        controls[4] = mode != 6;
        controls[7] = mode % 6;
        controls[12] = mode >= 6;
        float peak = 0;
        // At 100 BPM the second bar starts after 2.4 seconds.
        for (int block = 0; block * 256 < rate * 2.6; ++block) {
            d->run(instance, left.size());
            ok &= left == right;
            for (float v : left) {
                ok &= std::isfinite(v);
                if (block * 256 >= rate * 2.4)
                    peak = std::max(peak, std::abs(v));
            }
        }
        if (peak < .0001f) {
            std::cerr << "Silent mode " << mode << " at " << rate << '\n';
            ok = false;
        }
        controls[4] = controls[12] = 0;
        d->run(instance, left.size());
        ok &= left == input && right == input;
    }
    d->cleanup(instance);
    return ok;
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    auto lib = dlopen((std::string(argv[1]) + "ochin_backing_track.so").c_str(), RTLD_NOW);
    if (!lib) {
        std::cerr << dlerror() << '\n';
        return 1;
    }
    auto descriptor = reinterpret_cast<LV2_Descriptor_Function>(dlsym(lib, "lv2_descriptor"));
    if (!descriptor || !descriptor(0) || descriptor(1) ||
        std::strcmp(descriptor(0)->URI, "urn:ochin:backing-track"))
        return 1;
    for (double rate : {44100., 48000., 96000.})
        if (!check(descriptor(0), argv[1], rate))
            return 1;
    dlclose(lib);
}
