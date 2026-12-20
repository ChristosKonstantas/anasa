#ifndef PREPARED_SINGING_TIMELINE_HPP
#define PREPARED_SINGING_TIMELINE_HPP

#include "render/models/singing-voice/PhraseRenderTypes.hpp"
#include <vector>

namespace anasa
{
    // Immutable prepared content with numbered revisions.
    // This initial timeline uses equal-length phrases.
    class PreparedSingingTimeline
    {
    public:
        PreparedSingingTimeline(PhraseRenderFormat format, std::vector<std::vector<SingingRequest>> phrases);

        PhraseRenderFormat format() const noexcept;
        int phraseFrames() const noexcept;
        int phraseCount() const noexcept;
        int totalFrames() const noexcept;

        const SingingRequest& request(int phrase, int version) const;

    private:
        PhraseRenderFormat                       _format;
        std::vector<std::vector<SingingRequest>> _phrases;
        int                                      _phraseFrames = 0;
    };
}

#endif // PREPARED_SINGING_TIMELINE_HPP