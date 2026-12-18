#pragma once

#include <lv2/atom/forge.h>
#include <lv2/atom/util.h>
#include <lv2/patch/patch.h>
#include <lv2/worker/worker.h>
#include <lv2/state/state.h>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include "sequencer/midi_loop.hpp"

// One in-flight load per part. Only the worker touches scratch while busy.
// A later request supersedes a pending one without modifying worker storage.
struct MidiFiles {
    using Path = std::array<char, 1024>;
    static constexpr uint8_t partCount = 2;
    struct Part {
        Sequencer::LoopTrack track;
        Sequencer::MidiLoop scratch;
        Path wanted{}, loading{}, accepted{};
        bool busy = false, queued = false, notify = true;
        LV2_URID property = 0;
        // State save can run concurrently with the audio callback.
        std::atomic<unsigned> version{0};
        std::atomic<char> snapshot[1024]{};

        void publish(const Path& path)
        {
            accepted = path;
            ++version;
            for (size_t i = 0; i < path.size(); ++i) {
                snapshot[i] = path[i];
                if (!path[i]) break;
            }
            ++version;
            notify = true;
        }

        Path saved() const
        {
            Path result{};
            for (;;) {
                unsigned v = version.load();
                if (v & 1) continue;
                for (size_t i = 0; i < result.size(); ++i)
                    if (!(result[i] = snapshot[i].load())) break;
                if (version.load() == v) return result;
            }
        }
    } parts[partCount];

    const LV2_Atom_Sequence* input = nullptr;
    LV2_Atom_Sequence* output = nullptr;
    LV2_Worker_Schedule* scheduler = nullptr;
    LV2_Atom_Forge forge{};
    LV2_URID get = 0, set = 0, property = 0, value = 0, changed = 0;
    bool dirty = false;

    template<class T>
    static T* feature(const LV2_Feature* const* list, const char* uri)
    {
        for (; list && *list; ++list)
            if (!std::strcmp((*list)->URI, uri))
                return static_cast<T*>((*list)->data);
        return nullptr;
    }

    void init(const LV2_Feature* const* features)
    {
        auto map = feature<LV2_URID_Map>(features, LV2_URID__map);
        scheduler = feature<LV2_Worker_Schedule>(features, LV2_WORKER__schedule);
        if (!map) return;
        lv2_atom_forge_init(&forge, map);
        auto id = [map](const char* uri) { return map->map(map->handle, uri); };
        get = id(LV2_PATCH__Get);
        set = id(LV2_PATCH__Set);
        property = id(LV2_PATCH__property);
        value = id(LV2_PATCH__value);
        changed = id(LV2_STATE__StateChanged);
        parts[0].property = id("urn:ochin:backing-track#drumFile");
        parts[1].property = id("urn:ochin:backing-track#bassFile");
    }

    void handle(const LV2_Atom& atom)
    {
        if (atom.type != forge.Object || atom.size < sizeof(LV2_Atom_Object_Body)) return;
        auto obj = reinterpret_cast<const LV2_Atom_Object*>(&atom);
        const LV2_Atom *key = nullptr, *val = nullptr;
        lv2_atom_object_get(obj, property, &key, value, &val, 0);
        if (key && (key->type != forge.URID || key->size != sizeof(LV2_URID))) return;
        for (auto& part : parts) {
            if (key && reinterpret_cast<const LV2_Atom_URID*>(key)->body != part.property)
                continue;
            if (obj->body.otype == get) part.notify = true;
            if (obj->body.otype != set || !key || !val ||
                (val->type != forge.Path && val->type != forge.String)) continue;
            part.notify = true;
            if (val->size > part.wanted.size()) continue;
            const auto path = static_cast<const char*>(LV2_ATOM_BODY_CONST(val));
            if (val->size && path[val->size - 1]) continue;
            part.wanted.fill(0);
            std::memcpy(part.wanted.data(), path, val->size);
            part.queued = true;
            part.notify = false;
        }
    }

    void run()
    {
        if (!get) return;
        if (input && input->atom.type == forge.Sequence) {
            LV2_ATOM_SEQUENCE_FOREACH(input, ev) handle(ev->body);
        }
        for (uint8_t i = 0; i < partCount; ++i) {
            auto& part = parts[i];
            if (!part.queued || part.busy) continue;
            part.loading = part.wanted;
            part.queued = false;
            part.busy = true;
            if (!scheduler || scheduler->schedule_work(scheduler->handle, 1, &i)
                                  != LV2_WORKER_SUCCESS) {
                part.busy = false;
                part.notify = true;
            }
        }
        if (!output) return;
        const auto capacity = output->atom.size;
        if (capacity < sizeof(LV2_Atom_Sequence)) return;
        lv2_atom_forge_set_buffer(&forge, reinterpret_cast<uint8_t*>(output), capacity);
        LV2_Atom_Forge_Frame seq, obj;
        lv2_atom_forge_sequence_head(&forge, &seq, 0);
        for (auto& part : parts) {
            if (!part.notify) continue;
            const auto len = std::strlen(part.accepted.data());
            if (forge.offset + len + 96 > capacity) continue;
            lv2_atom_forge_frame_time(&forge, 0);
            lv2_atom_forge_object(&forge, &obj, 0, set);
            lv2_atom_forge_key(&forge, property);
            lv2_atom_forge_urid(&forge, part.property);
            lv2_atom_forge_key(&forge, value);
            lv2_atom_forge_path(&forge, part.accepted.data(), len);
            lv2_atom_forge_pop(&forge, &obj);
            part.notify = false;
        }
        if (dirty && forge.offset + 32 <= capacity) {
            lv2_atom_forge_frame_time(&forge, 0);
            lv2_atom_forge_object(&forge, &obj, 0, changed);
            lv2_atom_forge_pop(&forge, &obj);
            dirty = false;
        }
        lv2_atom_forge_pop(&forge, &seq);
    }

    bool load(uint8_t i)
    {
        auto& part = parts[i];
        if (!part.loading[0]) {
            part.scratch = {};
            return true;
        }
        try {
            if (part.scratch.load(part.loading.data(), i == 0)) return true;
        } catch (...) {}
        std::fprintf(stderr, "Ochin: invalid or unsupported MIDI file %s\n", part.loading.data());
        return false;
    }

    void accept(uint8_t i)
    {
        auto& part = parts[i];
        std::swap(part.track.pending, part.scratch);
        part.track.replace = true;
        part.publish(part.loading);
    }

    LV2_State_Status state(LV2_State_Store_Function store, LV2_State_Retrieve_Function retrieve,
                           LV2_State_Handle h, const LV2_Feature* const* features)
    {
        if (!get) return LV2_STATE_SUCCESS;
        auto paths = feature<LV2_State_Map_Path>(features, LV2_STATE__mapPath);
        auto release = feature<LV2_State_Free_Path>(features, LV2_STATE__freePath);
        for (uint8_t i = 0; i < partCount; ++i) {
            auto& part = parts[i];
            char* mapped = nullptr;
            if (store) {
                auto path = part.saved();
                if (!path[0]) continue;
                if (paths) mapped = paths->abstract_path(paths->handle, path.data());
                const char* data = mapped ? mapped : path.data();
                auto status = store(h, part.property, data, std::strlen(data) + 1,
                                    forge.Path, LV2_STATE_IS_POD);
                if (mapped) {
                    if (release) release->free_path(release->handle, mapped);
                    else std::free(mapped);
                }
                if (status != LV2_STATE_SUCCESS) return status;
            } else {
                size_t size = 0;
                uint32_t type = 0, flags = 0;
                auto data = static_cast<const char*>(retrieve(h, part.property, &size, &type, &flags));
                if (data && (type != forge.Path || !size || data[size - 1]))
                    return LV2_STATE_ERR_BAD_TYPE;
                if (data && data[0] && paths) mapped = paths->absolute_path(paths->handle, data);
                const char* path = mapped ? mapped : (data ? data : "");
                const bool fits = std::strlen(path) < part.loading.size();
                if (fits) std::strcpy(part.loading.data(), path);
                if (mapped) {
                    if (release) release->free_path(release->handle, mapped);
                    else std::free(mapped);
                }
                if (!fits || !load(i)) return LV2_STATE_ERR_UNKNOWN;
                accept(i);
            }
        }
        return LV2_STATE_SUCCESS;
    }
};
