#include <bits/stdc++.h>
#include <filesystem>

#include "./anim/animate.hpp"
#include "./object/obj.hpp"
#include "./param/parameter.hpp"

using namespace std;


int main() {
  filesystem::create_directories("render");

  canvas cnv(1024, 1024);
  Node ori(0, 0);

  HorizontalLine x_axis(ori);
  cnv.draw(&x_axis, Red,1);
  VerticalLine y_axis(ori);
  cnv.draw(&y_axis,Blue,1);

  Rotor circ(ori,400, Sapphire);
  Keyframe K(circ.arg,0.0f,2.0f*pi);
  Keyframe R(circ.len ,400.0f,20.0f);

  vector<tuple<Point*, int>> points = {
      {&circ, 1},
      // {&I, 1},
  };

  vector<tuple<Drawable*, int>> drawables = {
      //{&x_axis, 1},
      //{&y_axis, 1},
      // {&sr, 0},
      // {&seg, 0},
      // {&seg2, 0},
  };

  vector<tuple<Text*, int>> textItems = {
      // {&heightLabel, 0},
  };

  vector<Keyframe*> keys = {&K, &R};

  animate(points, drawables, textItems, cnv, keys, false);

  return 0;
}
