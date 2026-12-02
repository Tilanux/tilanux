add_executable(tilanux-toolkit-demo
    demo/main.cpp
)

target_link_libraries(tilanux-toolkit-demo PRIVATE tilanux-toolkit)

add_executable(tilanux-toolkit-gallery
    gallery/main.cpp
)

target_link_libraries(tilanux-toolkit-gallery PRIVATE tilanux-toolkit)
