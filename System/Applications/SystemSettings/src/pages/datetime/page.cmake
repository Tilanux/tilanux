find_package(TilanuxClients REQUIRED COMPONENTS timedate)
# The time-zone catalog and search live in the timedate client, which folds
# case with ICU itself; the page needs no ICU of its own.
target_link_libraries(settings-core PUBLIC Tilanux::TimeDateClient)
