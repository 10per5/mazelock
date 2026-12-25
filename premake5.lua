workspace("mazelock")
configurations({ "release", "debug" })

newoption({
	trigger = "backend",
	value = "wl|x11",
	description = "Rendering backend: wl (Wayland, default) or x11",
})

newoption({
	trigger = "wayland",
	description = "Build with the native Wayland backend (default)",
})

newoption({
	trigger = "wl",
	description = "Alias for --wayland (default)",
})

newoption({
	trigger = "x11",
	description = "Build with the X11 backend",
})

newoption({
	trigger = "usepng",
	description = "Load textures from PNG files instead of procedural generation",
})

newoption({
	trigger = "no-wasd",
	description = "Disable WASD movement keys (arrow keys always stay enabled)",
})

-- Wayland is the default backend; X11 is opt-in.
local backend = "wayland"
if _OPTIONS["x11"] then
	backend = "x11"
end
if _OPTIONS["wl"] or _OPTIONS["wayland"] then
	if _OPTIONS["x11"] then
		error("Choose either --x11 or --wl/--wayland, not both.")
	end
	backend = "wayland"
end
if _OPTIONS["backend"] then
	local b = string.lower(_OPTIONS["backend"])
	if b == "wl" or b == "wayland" then
		backend = "wayland"
	elseif b == "x11" or b == "x" then
		backend = "x11"
	else
		error("Unknown --backend value '%s' (expected wl or x11).", _OPTIONS["backend"])
	end
end

project("mazelock")
kind("ConsoleApp")
language("C++")
cppdialect("C++23")
targetdir("bin")
files({ "src/**.cpp" })
includedirs({ "src", "vendor", "/usr/include/libdrm", "/usr/include/drm" })
defines({ [[PASSWORD="world90s"]] })

filter("configurations:release")
optimize("Speed")
buildoptions({ "-march=native" })
buildoptions({ "-flto" })
linkoptions({ "-flto" })
defines({ "NDEBUG" })

filter("configurations:debug")
optimize("Debug")
linkoptions({ "-Wl,-Map=bin/mazelock.map" })
symbols("On")

filter("system:linux")
if backend == "wayland" then
	defines({ "USE_WAYLAND" })
	links({ "drm", "pthread", "rt", "wayland-client", "xkbcommon" })
else
	defines({ "USE_X11" })
	links({ "drm", "pthread", "X11", "Xext", "Xinerama" })
end
if _OPTIONS["usepng"] then
	defines({ "USEPNG" })
	links({ "png" })
end
if _OPTIONS["no-wasd"] then
	defines({ "WASD_MOVEMENT=0" })
else
	defines({ "WASD_MOVEMENT=1" })
end
