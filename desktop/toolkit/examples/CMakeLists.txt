add_executable(tilanux-ui-demo
    demo/main.cpp
)

target_link_libraries(tilanux-ui-demo PRIVATE tilanux-ui)

add_executable(tilanux-ui-gallery
    gallery/main.cpp
)

target_link_libraries(tilanux-ui-gallery PRIVATE tilanux-ui)
