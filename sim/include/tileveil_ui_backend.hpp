#pragma once

// TileVeil toolkit backend adapter. Both the TileVeil golden model and hardware
// targets expose write(offset, value): CSR writes map to AXI4-Lite and
// aperture writes go through the same tileveil_regs aperture registers.

#include "tileveil.hpp"
#include "ui_toolkit.h"

namespace tileveil {

template <typename Backend>
inline void ui_tileveil_backend_write(void *ctx, uint32_t offset, uint32_t value) {
    static_cast<Backend *>(ctx)->write(offset, value);
}

template <typename Backend>
inline ui_backend_t ui_tileveil_target_backend(Backend &p) {
    ui_backend_t b;
    b.ctx = &p;
    b.write = &ui_tileveil_backend_write<Backend>;
    b.commit = nullptr;
    return b;
}

inline void ui_tileveil_model_write(void *ctx, uint32_t offset, uint32_t value) {
    static_cast<TileVeil *>(ctx)->write(offset, value);
}

inline ui_backend_t ui_tileveil_model_backend(TileVeil &p) {
    ui_backend_t b;
    b.ctx = &p;
    b.write = &ui_tileveil_model_write;
    b.commit = nullptr;
    return b;
}

// Model updates are immediate, but drop CTRL.ENABLE before overwriting RAM so
// the next enable takes a rising edge and latches the new configuration when a
// model instance is reused across screens.
inline void tileveil_begin_update(TileVeil &p) {
    p.write(regs::kRegCtrl, 0);
}

template <typename Backend>
inline void tileveil_begin_update(Backend &p) {
    p.begin_update();
}

}  // namespace tileveil
