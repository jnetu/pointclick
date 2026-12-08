# Keeps the copy of the game assets next to the executable in step with the source, at every
# build of `pointclick` (the pointclick_assets target), so an asset added, changed or removed
# reaches the build folder, and the store package, without relinking:
#   cmake -DSOURCE=<repo>/assets -DDESTINATION=<executable dir>/assets -DMANIFEST=<state file>
#         -P cmake/MirrorAssets.cmake
# MANIFEST (outside DESTINATION) records the SHA-1 of every file this script copied, and only
# those are replaced or deleted. A file written in the copy afterwards (the editor saves there
# when the game runs without --rooms) is kept and reported with `aviso:`, never overwritten.
# Hidden entries (a file or folder whose name starts with `.`, like the Finder's .DS_Store) are
# not assets: never copied nor reported, and the ones an earlier run copied are removed.
# File names with `;` are not supported (CMake lists).
set(hidden "(^|/)[.]")
foreach(argument SOURCE DESTINATION MANIFEST)
    if(NOT ${argument})
        message(FATAL_ERROR "Use: cmake -DSOURCE=<assets> -DDESTINATION=<copia> "
                            "-DMANIFEST=<arquivo> -P MirrorAssets.cmake")
    endif()
endforeach()
if(NOT IS_DIRECTORY "${SOURCE}")
    message(FATAL_ERROR "Pasta de assets inexistente: ${SOURCE}")
endif()

# Absolute and with symlinks resolved, also for a folder that does not exist yet.
function(resolve path result)
    cmake_path(ABSOLUTE_PATH path NORMALIZE OUTPUT_VARIABLE path)
    string(REGEX REPLACE "(.)/+$" "\\1" path "${path}")
    set(missing "")
    while(NOT EXISTS "${path}")
        cmake_path(GET path FILENAME name)
        cmake_path(GET path PARENT_PATH parent)
        if(parent STREQUAL path)
            break()
        endif()
        set(missing "/${name}${missing}")
        set(path "${parent}")
    endwhile()
    file(REAL_PATH "${path}" path)
    set(${result} "${path}${missing}" PARENT_SCOPE)
endfunction()

resolve("${SOURCE}" source)
resolve("${DESTINATION}" destination)
if(source STREQUAL destination)
    return() # an in-source build: the executable already sits next to the assets
endif()
# Deleting inside a copy that holds the source would delete the source.
cmake_path(IS_PREFIX source "${destination}" destination_inside)
cmake_path(IS_PREFIX destination "${source}" source_inside)
if(destination_inside OR source_inside)
    message(FATAL_ERROR "A copia dos assets nao pode ficar dentro da fonte nem conter a fonte: "
                        "${source} e ${destination}")
endif()

# What the last run copied, if it wrote to this same folder. Without it (a build folder from
# before this script), a copy older than its source counts as stale and is replaced.
set(recorded_files "")
set(recorded_hashes "")
set(first_run TRUE)
if(EXISTS "${MANIFEST}")
    file(STRINGS "${MANIFEST}" lines)
    list(POP_FRONT lines header)
    if(header STREQUAL "destination ${destination}")
        set(first_run FALSE)
        foreach(line IN LISTS lines)
            if(line MATCHES "^([0-9a-f]+) (.+)$")
                list(APPEND recorded_hashes "${CMAKE_MATCH_1}")
                list(APPEND recorded_files "${CMAKE_MATCH_2}")
            endif()
        endforeach()
    endif()
endif()

file(GLOB_RECURSE files LIST_DIRECTORIES false RELATIVE "${source}" "${source}/*")
list(FILTER files EXCLUDE REGEX "${hidden}")
list(SORT files)
set(manifest "destination ${destination}\n")
set(notices "")
set(copied 0)
foreach(file IN LISTS files)
    set(original "${source}/${file}")
    set(copy "${destination}/${file}")
    file(SHA1 "${original}" wanted)
    set(recorded "")
    list(FIND recorded_files "${file}" index)
    if(index GREATER -1)
        list(GET recorded_hashes ${index} recorded)
    endif()
    if(IS_DIRECTORY "${copy}")
        list(APPEND notices "${copy} e uma pasta na copia e um arquivo na fonte, nada copiado")
        continue()
    endif()
    if(EXISTS "${copy}")
        file(SHA1 "${copy}" current)
        if(current STREQUAL wanted)
            string(APPEND manifest "${wanted} ${file}\n")
            continue()
        endif()
        set(untouched FALSE)
        if(current STREQUAL recorded)
            set(untouched TRUE) # the copy this script made: the source changed since
        elseif(first_run AND NOT "${copy}" IS_NEWER_THAN "${original}")
            set(untouched TRUE) # strictly older than its source: an old copy
        endif()
        if(NOT untouched)
            # Notices are list items: one string each, and no `;` in the text.
            string(CONCAT notice "${copy} mudou na pasta da build e ficou como estava (a fonte "
                                 "nao foi copiada por cima: leve a mudanca para ${original} ou "
                                 "apague a copia)")
            list(APPEND notices "${notice}")
            if(recorded)
                string(APPEND manifest "${recorded} ${file}\n")
            endif()
            continue()
        endif()
    endif()
    cmake_path(GET copy PARENT_PATH folder)
    file(MAKE_DIRECTORY "${folder}")
    file(COPY_FILE "${original}" "${copy}")
    string(APPEND manifest "${wanted} ${file}\n")
    math(EXPR copied "${copied} + 1")
endforeach()

# Files this script copied that the source no longer has.
set(removed "")
foreach(file hash IN ZIP_LISTS recorded_files recorded_hashes)
    set(copy "${destination}/${file}")
    if(file IN_LIST files OR NOT EXISTS "${copy}" OR IS_DIRECTORY "${copy}")
        continue()
    endif()
    file(SHA1 "${copy}" current)
    if(current STREQUAL hash)
        file(REMOVE "${copy}")
        list(APPEND removed "${file}")
    elseif(NOT file MATCHES "${hidden}") # a hidden one changed in the copy: no longer ours
        list(APPEND notices "${copy} saiu da fonte, mas mudou na pasta da build e ficou")
        string(APPEND manifest "${hash} ${file}\n")
    endif()
endforeach()
# The folders those files leave empty, when the source no longer has them either.
foreach(file IN LISTS removed)
    cmake_path(GET file PARENT_PATH folder)
    while(folder AND NOT IS_DIRECTORY "${source}/${folder}")
        file(GLOB rest LIST_DIRECTORIES true "${destination}/${folder}/*")
        if(rest)
            break()
        endif()
        file(REMOVE_RECURSE "${destination}/${folder}") # empty: nothing of anyone else goes
        cmake_path(GET folder PARENT_PATH folder)
    endwhile()
endforeach()

# Files only the copy has are left alone (an editor `save` there, say). The first run lists
# them once: in a build folder from before this script they may be leftovers.
if(first_run AND IS_DIRECTORY "${destination}")
    file(GLOB_RECURSE present LIST_DIRECTORIES false RELATIVE "${destination}" "${destination}/*")
    list(FILTER present EXCLUDE REGEX "${hidden}")
    foreach(file IN LISTS present)
        if(NOT file IN_LIST files)
            string(CONCAT notice "${destination}/${file} nao existe na fonte e ficou (apague-o se "
                                 "for sobra de uma build antiga)")
            list(APPEND notices "${notice}")
        endif()
    endforeach()
endif()

file(WRITE "${MANIFEST}.tmp" "${manifest}")
file(RENAME "${MANIFEST}.tmp" "${MANIFEST}")
list(LENGTH removed removed_count)
if(copied GREATER 0 OR removed_count GREATER 0)
    message(STATUS "assets: ${copied} copiado(s), ${removed_count} removido(s) em ${destination}")
endif()
foreach(notice IN LISTS notices)
    message(NOTICE "aviso: ${notice}")
endforeach()
