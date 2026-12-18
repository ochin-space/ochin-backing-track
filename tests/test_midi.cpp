#include <lv2/atom/forge.h>
#include <lv2/patch/patch.h>
#include <lv2/state/state.h>
#include <lv2/worker/worker.h>
#include <dlfcn.h>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " #test << '\n'; return 1; } } while (0)

struct Host {
    std::map<std::string, LV2_URID> ids;
    std::map<LV2_URID, std::string> paths;
    const LV2_Worker_Interface* worker;
    LV2_Handle instance;
    LV2_URID_Map map{this, [](void* h, const char* uri) {
        auto& table = static_cast<Host*>(h)->ids;
        auto& id = table[uri];
        if (!id) id = table.size();
        return id;
    }};
    LV2_Worker_Schedule scheduler{this, [](void* h, uint32_t size, const void* data) {
        auto& host = *static_cast<Host*>(h);
        return host.worker->work(host.instance, [](void* ctx, uint32_t n, const void* result) {
            auto& host = *static_cast<Host*>(ctx);
            return host.worker->work_response(host.instance, n, result);
        }, h, size, data);
    }};
};

int main(int argc, char** argv)
{
    CHECK(argc == 2);
    std::string dir = argv[1];
    auto lib = dlopen((dir + "ochin_backing_track.so").c_str(), RTLD_NOW);
    CHECK(lib);
    auto desc = reinterpret_cast<LV2_Descriptor_Function>(dlsym(lib, "lv2_descriptor"))(0);
    Host host;
    host.worker = static_cast<const LV2_Worker_Interface*>(desc->extension_data(LV2_WORKER__interface));
    auto state = static_cast<const LV2_State_Interface*>(desc->extension_data(LV2_STATE__interface));
    CHECK(host.worker && state);
    LV2_Feature map{LV2_URID__map, &host.map}, worker{LV2_WORKER__schedule, &host.scheduler};
    const LV2_Feature* features[] = {&map, &worker, nullptr};
    auto h = host.instance = desc->instantiate(desc, 48000, argv[1], features);
    CHECK(h);
    float c[23]{};
    c[5] = 1; // The retired oscillator must stay silent even with old presets.
    c[6] = 440; c[18] = .2f;
    c[9] = 240;
    for (int i : {10,12,13,14,15,17}) c[i] = 1;
    c[22] = 4;
    for (int i = 4; i < 23; ++i) desc->connect_port(h, i, &c[i]);
    std::array<float, 4800> l{}, r{};
    desc->connect_port(h, 2, l.data());
    desc->connect_port(h, 3, r.data());
    alignas(8) uint8_t in[4096]{}, out[4096]{};
    desc->connect_port(h, 23, in);
    desc->connect_port(h, 24, out);
    LV2_Atom_Forge forge;
    lv2_atom_forge_init(&forge, &host.map);
    auto render = [&](std::string drum = "", std::string bass = "") {
        lv2_atom_forge_set_buffer(&forge, in, sizeof(in));
        LV2_Atom_Forge_Frame seq, obj;
        lv2_atom_forge_sequence_head(&forge, &seq, 0);
        for (auto k : {"drumFile", "bassFile"}) {
            auto& path = k[0] == 'd' ? drum : bass;
            if (path.empty()) continue;
            lv2_atom_forge_frame_time(&forge, 0);
            lv2_atom_forge_object(&forge, &obj, 0, host.ids.at(LV2_PATCH__Set));
            lv2_atom_forge_key(&forge, host.ids.at(LV2_PATCH__property));
            lv2_atom_forge_urid(&forge, host.ids.at(std::string("urn:ochin:backing-track#") + k));
            lv2_atom_forge_key(&forge, host.ids.at(LV2_PATCH__value));
            lv2_atom_forge_path(&forge, path.c_str(), path.size());
            lv2_atom_forge_pop(&forge, &obj);
        }
        lv2_atom_forge_pop(&forge, &seq);
        reinterpret_cast<LV2_Atom*>(out)->size = sizeof(out) - 8;
        desc->run(h, l.size());
        return l;
    };
    // At 240 BPM and 48 kHz, a 3/8 bar lasts exactly 18,000 frames.
    // Compare each isolated factory part with its 4/4 reference. When
    // either part uses an external 4/4 file the selector must have no effect.
    float meter = 0;
    desc->connect_port(h, 25, &meter);
    auto phrase = [&](int part, float selection, int custom) {
        c[8] = c[16] = 0;
        render();
        c[7] = custom == 8 ? 2 : 0;
        c[20] = custom == 16 ? 2 : 0;
        meter = selection;
        c[part] = 1;
        if (custom) c[custom] = 1;
        std::vector<float> result;
        for (int i = 0; i < 5; ++i) {
            auto block = render();
            result.insert(result.end(), block.begin(), block.end());
        }
        return result;
    };
    render(dir + "patterns/drums/rock/01.mid", dir + "patterns/bass/rock/01.mid");
    for (int part : {8, 16}) {
        auto four = phrase(part, 0, 0);
        auto three = phrase(part, 5, 0);
        CHECK(std::equal(four.begin(), four.begin() + 18000, three.begin()));
        CHECK(four != three);
        auto mixed = phrase(part, 0, 24 - part);
        CHECK(mixed == phrase(part, 5, 24 - part));
    }
    c[8] = c[16] = c[7] = c[20] = meter = 0;
    const decltype(l) silence{};
    CHECK(render() == silence);
    c[16] = 1;
    const auto first = render();
    CHECK(first != silence);
    std::vector<decltype(l)> reference;
    for (int i = 1; i < 10; ++i) reference.push_back(render());
    c[16] = 0;
    render();
    c[16] = 1;
    CHECK(render() == first);
    c[20] = 1;
    for (auto& expected : reference) CHECK(render() == expected);
    auto second = render();
    // Rock variations share their first pitch. Check the following attack.
    auto next = render();
    CHECK(second != silence && next != reference[0]);
    c[16] = 0;
    render();
    c[16] = 1;
    for (int inst = 0; inst < 3; ++inst) {
        c[21] = inst;
        c[22] = inst;
        auto sound = render();
        CHECK(sound != silence && sound != first);
        c[16] = 0;
        render();
        c[16] = 1;
    }
    c[21] = 0; c[22] = 4;
    c[7] = c[20] = 2;
    const auto drum = dir + "patterns/drums/jazz/02.mid";
    const auto bass = dir + "patterns/bass/rock/01.mid";
    CHECK(render(drum, bass) == first);
    c[16] = 0;
    render();
    c[8] = 1;
    CHECK(render() != silence);
    c[8] = 0;
    render("", dir + "manifest.ttl");
    const auto combined = dir + "patterns/rock/01.mid";
    auto drumRef = phrase(8, 0, 0);
    // Each pitch and velocity layer cycles through four sample takes.
    auto bassCycle = [&](int selection, int custom) {
        std::vector<std::vector<float>> takes;
        for (int i = 0; i < 4; ++i) takes.push_back(phrase(16, selection, custom));
        return takes;
    };
    auto bassRef = bassCycle(0, 0);
    c[16] = 0;
    render(combined, combined);
    CHECK(phrase(8, 5, 8) == drumRef);
    CHECK(bassCycle(5, 16) == bassRef);
    c[16] = 0;
    render();
    CHECK(state->save(h, [](void* ctx, uint32_t key, const void* data, size_t, uint32_t, uint32_t) {
        static_cast<Host*>(ctx)->paths[key] = static_cast<const char*>(data);
        return LV2_STATE_SUCCESS;
    }, &host, 0, features) == LV2_STATE_SUCCESS);
    CHECK(host.paths.size() == 2);
    CHECK(host.paths.at(host.ids.at("urn:ochin:backing-track#bassFile")) == combined);
    CHECK(host.paths.at(host.ids.at("urn:ochin:backing-track#drumFile")) == combined);
    render(drum, dir + "patterns/pop/02.mid");
    CHECK(phrase(8, 0, 8) != drumRef);
    CHECK(state->restore(h, [](void* ctx, uint32_t key, size_t* size, uint32_t* type, uint32_t*) -> const void* {
        auto& host = *static_cast<Host*>(ctx);
        auto& s = host.paths.at(key);
        *size = s.size() + 1;
        *type = host.ids.at(LV2_ATOM__Path);
        return s.c_str();
    }, &host, 0, features) == LV2_STATE_SUCCESS);
    CHECK(bassCycle(0, 16) == bassRef);
    CHECK(phrase(8, 5, 8) == drumRef);
    CHECK(bassCycle(5, 16) == bassRef);
    desc->cleanup(h);
    dlclose(lib);
}
