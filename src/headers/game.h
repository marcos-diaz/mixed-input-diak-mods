#pragma once

namespace mod::game {

/// Game-specific mod initialization entrypoint implemented by each `src/<game_name>.cpp`.
bool Install();

} // namespace mod::game
