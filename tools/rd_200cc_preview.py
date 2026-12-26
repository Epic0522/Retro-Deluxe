"""Alias the existing 150cc atlas row with an independent 3/2 clock."""
def apply_header(text):
    if 'UiMovie200Stream' in text:return text
    marker='};\nstruct UiMovieRegionInfo'
    alias='{"movies/class_top.gmv",256,256,400,59.93999863f},\n'
    code='''};
inline constexpr unsigned UiMovie200Stream=sizeof(UiMovieStreams)/sizeof(UiMovieStreams[0])-1;
inline constexpr std::uint64_t uiMenuMovieTicks(unsigned stream,std::uint64_t ticks){
 return stream==UiMovie200Stream?ticks+ticks/2:ticks;
}
struct UiMovieRegionInfo'''
    assert marker in text;text=text.replace(marker,alias+code)
    marker='inline constexpr UiMovieRegionInfo UiMovieRegions[]={\n';assert marker in text
    return text.replace(marker,marker+'{"class_movie_6",UiMovie200Stream,0.f,0.257812500f,1.f,0.386718750f},\n')
