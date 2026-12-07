# Drawing a Road Along a Catmull–Rom Spline

This C++ program reads five points from `Assignment Points.txt` and draws a smooth curve through them. It uses OpenGL to build a road along the curve. The image `road.png` gives the road its white edges and yellow dashes.

## How to run on Windows

1. Extract the ZIP and open the **MSYS2 UCRT64** terminal.
2. If this is your first run, install the compiler and libraries with this command:

   ```sh
   pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-gdk-pixbuf2
   ```

3. In the terminal, go to the extracted `GraphicsDev` folder containing `main.cpp` and `Makefile`. Build and run the program:

   ```sh
   make
   ./spline.exe "Assignment Points.txt" road.png 0.55
   ```

The command takes three inputs in order: the points file, a PNG or JPEG texture, and the road width. The example uses a width of `0.55`. To see a narrower road, run the same command with `0.3`.

## Output

The left side of the window shows the five points and the curve passing through them. The right side shows the textured road. Press **W** to see the triangles that form the road, and press **W** again to bring back the texture.

The program saves a screenshot as `output.png` in the same folder.
