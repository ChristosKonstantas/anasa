#include "render/models/singing-voice/PhraseRenderTypes.hpp"

namespace anasa
{
    PhraseRenderCancelled::PhraseRenderCancelled()
        : std::runtime_error("Phrase rendering cancelled")
    {}
} // namespace anasa