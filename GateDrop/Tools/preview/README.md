# Looking at the place without Unreal

A rough copy of what Unreal draws, from the same C++ and the same models, for checking shapes, colours and where things stand.
The light, the sky, dust and the display are only in the real game.

    cmake -S Tests -B Tests/build && cmake --build Tests/build     # from the GateDrop folder
    cd Tools/preview && ../../Tests/build/gatedrop_scene 40        # 40 seconds into a race
    cd ../.. && python -m http.server                              # then open http://localhost:8000/Tools/preview/

In the page's console, `shot([x, y, z], [x, y, z], 70)` looks from one place to another, 70 degrees wide. `D.riders` says where everybody is.
