"""Audited native observation-site semantics, never runtime count rewrites.

The complete canonical source hash must match. Unknown or changed sources stay
unclassified. A match describes the literal sites, not native dependency closure.
"""
NATIVE_SERVICE_OBSERVATIONS={
    ('src/platform/native_tu15_millisecond_clock.hpp','run_admitted'):
        'b2f42e0586cfb5aef4eba5a822a6a43c0b39bc33c0872f0d84ffc9f1d29a637a',
    ('src/campaign/native_campaign_map_clock_retirement_tu15.hpp','drain_empty_sound_clock'):
        'c116a68f85454ca01a65474f20609931e98e3fb5690999a5233658daa75bd669',
    ('src/audio/dsp/native_tu15_sound_dsp_image_load_effects.hpp','deliver_publish_service_site'):
        'e3ffa666e3297d027fed6d74a71bb0d09b1126b5bf2770b30b496e8e2a66d213',
}


def native_service_observation(source,canonical_sha256,symbol):
    return NATIVE_SERVICE_OBSERVATIONS.get((source,symbol))==canonical_sha256
