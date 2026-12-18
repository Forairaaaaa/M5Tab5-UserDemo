foreach(board IN ITEMS tab5 tab5x)
    file(SHA256 "${site}/${board}/app.js" js)
    file(SHA256 "${site}/${board}/app.wasm" wasm)
    string(SHA256 hash "${js}${wasm}")
    string(SUBSTRING "${hash}" 0 16 ${board}_version)
endforeach()

# Both boards share a single lazy-loaded track.
configure_file("${CMAKE_CURRENT_LIST_DIR}/../../tab5/audio/canon_in_d.mp3" "${site}/canon_in_d.mp3" COPYONLY)
file(READ "${CMAKE_CURRENT_LIST_DIR}/gallery.css" style)
file(READ "${CMAKE_CURRENT_LIST_DIR}/gallery.js" gallery)
file(READ "${CMAKE_CURRENT_LIST_DIR}/../screen.js" screen)
configure_file("${CMAKE_CURRENT_LIST_DIR}/index.html" "${site}/index.html" @ONLY)
