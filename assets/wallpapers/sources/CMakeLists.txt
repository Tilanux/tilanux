cmake_minimum_required(VERSION 3.5)
project(tilanux-wallpapers)

set(BACKGROUNDS
	default.jpg
	alpine-lake.jpg
	alpine-peaks.jpg
	coastal-cliffs.jpg
	emerald-cove.jpg
	glacier-lagoon.jpg
	golden-dusk.jpg
	iceland-coast.jpg
	namib-dunes.jpg
	ocean-surf.jpg
)

set(MOTION_BACKGROUNDS
	motion/alaskan-aurora.mp4
	motion/alaskan-aurora.jpg
	motion/steens-clouds.mp4
	motion/steens-clouds.jpg
	motion/svartifoss-falls.mp4
	motion/svartifoss-falls.jpg
)

install(FILES ${BACKGROUNDS} DESTINATION /usr/share/backgrounds/tilanux)
install(FILES ${MOTION_BACKGROUNDS} DESTINATION /usr/share/backgrounds/tilanux/motion)
