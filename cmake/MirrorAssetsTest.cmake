# Checks cmake/MirrorAssets.cmake on throwaway folders (run as a CTest test):
#   cmake -DSCRIPT=<repo>/cmake/MirrorAssets.cmake -DWORK_DIR=<scratch> -P cmake/MirrorAssetsTest.cmake
if(NOT SCRIPT OR NOT WORK_DIR)
    message(FATAL_ERROR "Use: cmake -DSCRIPT=<MirrorAssets.cmake> -DWORK_DIR=<pasta> "
                        "-P MirrorAssetsTest.cmake")
endif()
set(source "${WORK_DIR}/assets")
set(copy "${WORK_DIR}/bin/assets")
set(manifest "${WORK_DIR}/assets.sha1")
set(failures "")

# A folder as text: "path: content" per file and "path/" per folder, sorted. Hidden entries are
# left out (not assets: checked apart).
function(listing directory result)
    set(text "")
    if(IS_DIRECTORY "${directory}")
        file(GLOB_RECURSE entries LIST_DIRECTORIES true RELATIVE "${directory}" "${directory}/*")
        list(FILTER entries EXCLUDE REGEX "(^|/)[.]")
        list(SORT entries)
        foreach(entry IN LISTS entries)
            if(IS_DIRECTORY "${directory}/${entry}")
                string(APPEND text "${entry}/\n")
            else()
                file(READ "${directory}/${entry}" content)
                string(APPEND text "${entry}: ${content}\n")
            endif()
        endforeach()
    endif()
    set(${result} "${text}" PARENT_SCOPE)
endfunction()

# Runs the script: `code` is its exit code and `output` what it printed.
function(mirror from to)
    execute_process(COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${from}" "-DDESTINATION=${to}"
                            "-DMANIFEST=${manifest}" -P "${SCRIPT}"
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    set(code "${result}" PARENT_SCOPE)
    set(output "${out}${err}" PARENT_SCOPE)
endfunction()

# A file of the copy, or "(ausente)": a deleted file is a failure to report, not a crash.
function(read_copy file result)
    set(text "(ausente)")
    if(EXISTS "${copy}/${file}")
        file(READ "${copy}/${file}" text)
    endif()
    set(${result} "${text}" PARENT_SCOPE)
endfunction()

macro(expect_equal what actual expected)
    if(NOT "${actual}" STREQUAL "${expected}")
        list(APPEND failures "${what}: veio\n${actual}\nesperado\n${expected}")
    endif()
endmacro()

# Whether the last run printed `text` (wanted: TRUE or FALSE).
macro(expect_output what text wanted)
    string(FIND "${output}" "${text}" position)
    if(position EQUAL -1)
        set(found FALSE)
    else()
        set(found TRUE)
    endif()
    if(NOT found STREQUAL "${wanted}")
        list(APPEND failures "${what}: '${text}' na saida = ${found}, esperado ${wanted}:\n${output}")
    endif()
endmacro()

macro(expect_mirror what)
    listing("${source}" wanted)
    listing("${copy}" got)
    expect_equal("${what}" "${got}" "${wanted}")
endmacro()

macro(expect_exists what path wanted)
    if(EXISTS "${path}")
        set(exists TRUE)
    else()
        set(exists FALSE)
    endif()
    if(NOT exists STREQUAL "${wanted}")
        list(APPEND failures "${what}: ${path} existe = ${exists}, esperado ${wanted}")
    endif()
endmacro()

# 1. The first build: the copy does not exist yet. Hidden files and folders are not copied.
file(REMOVE_RECURSE "${WORK_DIR}")
file(WRITE "${source}/rooms/first.room" "id = first\n")
file(WRITE "${source}/sprites/player.png" "v1")
file(WRITE "${source}/sprites/old/gone.png" "old art")
file(WRITE "${source}/.DS_Store" "finder")
file(WRITE "${source}/sprites/.DS_Store" "finder")
file(WRITE "${source}/.cache/notes.txt" "hidden folder")
mirror("${source}" "${copy}")
expect_equal("codigo da primeira copia" "${code}" "0")
expect_mirror("primeira copia")
expect_exists("oculto na raiz" "${copy}/.DS_Store" FALSE)
expect_exists("oculto numa pasta" "${copy}/sprites/.DS_Store" FALSE)
expect_exists("pasta oculta" "${copy}/.cache" FALSE)

# 2. The source changes: a file edited, one added, a folder removed. The copy follows, the empty
#    folder included, with nothing to report.
file(WRITE "${source}/sprites/player.png" "v2")
file(WRITE "${source}/sprites/cenario/stage_sky.png" "new")
file(REMOVE_RECURSE "${source}/sprites/old")
mirror("${source}" "${copy}")
expect_equal("codigo da atualizacao" "${code}" "0")
expect_mirror("copia atualizada")
expect_output("atualizacao" "aviso:" FALSE)
mirror("${source}" "${copy}")
expect_output("segunda rodada sem mudanca" "copiado" FALSE)

# 3. Written in the copy (the editor saves there without --rooms): kept and reported, also when
#    the source changes the file or drops it. A file only the copy has is never deleted.
file(WRITE "${copy}/rooms/first.room" "id = first\n# editado na build\n")
file(WRITE "${copy}/rooms/novo.room" "id = novo\n")
file(WRITE "${source}/rooms/first.room" "id = first\nroom.width = 2560\n")
mirror("${source}" "${copy}")
expect_equal("codigo com copia editada" "${code}" "0")
read_copy("rooms/first.room" kept)
expect_equal("sala editada na build" "${kept}" "id = first\n# editado na build\n")
expect_output("sala editada na build" "rooms/first.room mudou na pasta da build" TRUE)
file(REMOVE "${source}/rooms/first.room")
mirror("${source}" "${copy}")
read_copy("rooms/first.room" kept)
expect_equal("sala editada que saiu da fonte" "${kept}" "id = first\n# editado na build\n")
expect_output("sala editada que saiu da fonte" "rooms/first.room saiu da fonte" TRUE)
if(NOT EXISTS "${copy}/rooms/novo.room")
    list(APPEND failures "rooms/novo.room, que so a copia tem, foi apagado")
endif()
expect_output("arquivo so da copia" "novo.room" FALSE)

# 4. A build folder from before this script (no manifest): a copy older than its source is
#    replaced, one newer is kept, and a file only the copy has stays and is listed once.
file(REMOVE_RECURSE "${WORK_DIR}")
file(WRITE "${copy}/stale.txt" "copia antiga")
file(WRITE "${copy}/leftover.png" "de uma build antiga")
file(WRITE "${copy}/.DS_Store" "finder") # hidden: neither a leftover to list nor deleted
execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 1.1) # mtimes of 1 s on some file systems
file(WRITE "${source}/stale.txt" "fonte")
file(WRITE "${source}/edited.room" "fonte")
file(WRITE "${copy}/edited.room" "editado na build") # not older: kept, even with the same mtime
mirror("${source}" "${copy}")
expect_equal("codigo sem manifesto" "${code}" "0")
read_copy("stale.txt" text)
expect_equal("copia antiga sem manifesto" "${text}" "fonte")
read_copy("edited.room" text)
expect_equal("copia mais nova sem manifesto" "${text}" "editado na build")
expect_output("sobra listada" "leftover.png nao existe na fonte" TRUE)
expect_output("oculto fora da lista de sobras" ".DS_Store" FALSE)
expect_exists("oculto da copia antiga" "${copy}/.DS_Store" TRUE)
mirror("${source}" "${copy}")
expect_output("sobra listada so uma vez" "leftover.png" FALSE)
if(NOT EXISTS "${copy}/leftover.png")
    list(APPEND failures "leftover.png, que so a copia tem, foi apagado")
endif()

# 5. Guards: the same folder is a no-op, a copy inside the source or around it and a missing
#    argument are refused, and the source is never touched.
listing("${source}" before)
mirror("${source}" "${source}")
expect_equal("codigo com a mesma pasta" "${code}" "0")
mirror("${source}" "${source}/bin/assets")
if(code EQUAL 0)
    list(APPEND failures "copia dentro da fonte aceita")
endif()
mirror("${source}" "${WORK_DIR}")
if(code EQUAL 0)
    list(APPEND failures "copia em volta da fonte aceita")
endif()
mirror("" "${copy}")
if(code EQUAL 0)
    list(APPEND failures "fonte vazia aceita")
endif()
listing("${source}" after)
expect_equal("fonte depois das recusas" "${after}" "${before}")
if(NOT EXISTS "${copy}/leftover.png")
    list(APPEND failures "a copia perdeu arquivos numa chamada recusada")
endif()

# 6. A hidden file an earlier version of this script copied (recorded in the manifest) goes
#    away, silently. One the copy made itself (the Finder browsing it) is left alone, also
#    silently, and so is a recorded one that changed in the copy.
file(REMOVE_RECURSE "${WORK_DIR}")
file(WRITE "${source}/rooms/first.room" "id = first\n")
file(WRITE "${source}/sprites/player.png" "v1")
file(WRITE "${source}/sprites/.DS_Store" "finder")
file(WRITE "${source}/rooms/.DS_Store" "finder")
mirror("${source}" "${copy}")
file(WRITE "${copy}/sprites/.DS_Store" "finder")             # as the old version copied it
file(WRITE "${copy}/rooms/.DS_Store" "finder, then browsed") # copied, then changed in the copy
file(WRITE "${copy}/.DS_Store" "made in the copy")
file(SHA1 "${source}/sprites/.DS_Store" hash)
file(READ "${manifest}" recorded)
file(WRITE "${manifest}" "${recorded}${hash} sprites/.DS_Store\n${hash} rooms/.DS_Store\n")
mirror("${source}" "${copy}")
expect_equal("codigo com ocultos antigos" "${code}" "0")
expect_exists("oculto copiado antes" "${copy}/sprites/.DS_Store" FALSE)
expect_exists("oculto copiado e mudado na copia" "${copy}/rooms/.DS_Store" TRUE)
expect_exists("oculto feito na copia" "${copy}/.DS_Store" TRUE)
expect_output("ocultos sem aviso" "aviso:" FALSE)
expect_output("oculto antigo removido" "1 removido" TRUE)
expect_mirror("copia sem ocultos")

if(failures)
    list(JOIN failures "\n\n" report)
    message(FATAL_ERROR "MirrorAssets.cmake:\n${report}")
endif()
message(STATUS "MirrorAssets OK")
