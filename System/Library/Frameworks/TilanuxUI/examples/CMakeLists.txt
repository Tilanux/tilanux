add_executable(tilanux-ui-demo
    demo/Main.cpp
)

target_link_libraries(tilanux-ui-demo PRIVATE tilanux-ui)

add_executable(tilanux-ui-gallery
    gallery/Main.cpp
)

target_link_libraries(tilanux-ui-gallery PRIVATE tilanux-ui)
