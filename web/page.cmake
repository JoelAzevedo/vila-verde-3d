# Puts the page together: cmake -DWEB=web -DDATA=data -DOUT=build-web -P web/page.cmake
# The facts and the stitches of the start screen, the number of places with a story and the size of the program go into it; the fonts
# lie next to it.
file(READ ${WEB}/index.html PAGE)
file(READ ${DATA}/history.json HISTORY)
string(REGEX REPLACE "^[ \n]*\\[|\\][ \n]*$" "" HISTORY "${HISTORY}")
string(REGEX REPLACE "\n *" "" HISTORY "${HISTORY}")
file(READ ${DATA}/start.txt STITCHES)
string(REPLACE "\n" "" STITCHES "${STITCHES}")
file(READ ${DATA}/stories.json TOLD)
string(REGEX MATCHALL "\"id\": \"" TOLD "${TOLD}")
list(LENGTH TOLD PLACES)
file(SIZE ${OUT}/vila_verde.wasm BYTES)
string(REPLACE "/*history*/" "${HISTORY}" PAGE "${PAGE}")
string(REPLACE "/*stitches*/" "${STITCHES}" PAGE "${PAGE}")
string(REPLACE "@STORIES@" "${PLACES}" PAGE "${PAGE}")
string(REPLACE "@WASM_BYTES@" "${BYTES}" PAGE "${PAGE}")
file(WRITE ${OUT}/index.html "${PAGE}")
file(COPY ${DATA}/fonts/Inter-Medium-latin.ttf ${DATA}/fonts/Inter-SemiBold-latin.ttf
  ${DATA}/linen/LinenSerif-Medium.ttf ${DATA}/linen/LinenSerif-SemiBold.ttf ${DATA}/linen/LinenSerif-MediumItalic.ttf DESTINATION ${OUT})
