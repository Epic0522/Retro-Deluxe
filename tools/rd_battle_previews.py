"""Append battle atlases before the existing independent 200cc alias."""
def apply_header(text):
    if '#include <mkw/rd_battle_movie_streams.inc>' in text:
        return text
    marker='#include <mkw/rd_movie_streams.inc>\n'
    assert marker in text and 'UiMovie200Stream' in text
    text=text.replace(marker,marker+'#include <mkw/rd_battle_movie_streams.inc>\n')
    marker='struct UiMovieRegionInfo'
    text=text.replace(marker,'inline constexpr unsigned UiBattleMovieStreamBase=UiMovie200Stream-12;\n'+marker)
    marker='#include <mkw/rd_movie_regions.inc>\n'
    assert marker in text
    return text.replace(marker,marker+'#include <mkw/rd_battle_movie_regions.inc>\n')
