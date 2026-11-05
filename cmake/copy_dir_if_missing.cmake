# cmake -DSRC=<dir> -DDST=<dir> -P copy_dir_if_missing.cmake
# Copies SRC to DST only when DST does not exist yet. Used for PCSX2's shader cache next to the exe: the game adds to
# it as it plays, and copying the build's seed over it on every build threw that away, so every new build compiled
# shaders again the first time an effect appeared (a hitch at scene changes).
if(NOT EXISTS "${DST}")
    file(COPY "${SRC}/" DESTINATION "${DST}")
endif()
