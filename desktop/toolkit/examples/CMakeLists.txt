add_executable(titanium-toolkit-demo
    demo/main.cpp
)

target_link_libraries(titanium-toolkit-demo PRIVATE titanium-toolkit)

add_executable(titanium-toolkit-gallery
    gallery/main.cpp
)

target_link_libraries(titanium-toolkit-gallery PRIVATE titanium-toolkit)
