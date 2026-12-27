#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace lamp::live::dsl {

struct SpriteFrameDeclaration {
  std::string name;
  std::string bitmap;
};

struct PaletteEntry {
  char key;
  std::string colorExpression;
};

struct PaletteDeclaration {
  std::string name;
  std::vector<PaletteEntry> entries;
};

struct SpriteDeclaration {
  std::string name;
  std::string bitmap;
  std::string paletteName;
  std::vector<SpriteFrameDeclaration> frames;
};

struct TextDeclaration {
  std::string name;
  std::string content;
};

struct LayerDeclaration {
  std::string name;
  std::string spriteName;
  std::string colorExpression;
  std::string xExpression;
  std::string yExpression;
  std::string scaleExpression;
  std::string rotationExpression;
  std::string blendMode;
  std::string visibleExpression;
  std::string frameExpression;
  std::string zExpression;
  std::string alphaExpression;
  std::string smoothExpression;
  uint32_t colorLine = 0;
  uint32_t xLine = 0;
  uint32_t yLine = 0;
  uint32_t scaleLine = 0;
  uint32_t rotationLine = 0;
  uint32_t blendLine = 0;
  uint32_t visibleLine = 0;
  uint32_t frameLine = 0;
  uint32_t zLine = 0;
  uint32_t alphaLine = 0;
  uint32_t smoothLine = 0;
  uint32_t useLine = 0;
};

struct ForLoopStatement {
  std::string loopVariable;
  std::string startExpression;
  std::string endExpression;
  std::string stepExpression;
  std::string comparisonOperator;
  uint32_t line = 0;
  size_t layersBefore = 0;  // layers written above the loop: they are drawn under it
  std::vector<LayerDeclaration> body;
};

struct ClockBlock {
  bool hasBlock = false;
  std::string enabledExpression;
  std::string zExpression;
  std::string blendMode;
  std::string alphaExpression;
  uint32_t enabledLine = 0;
  uint32_t zLine = 0;
  uint32_t blendLine = 0;
  uint32_t alphaLine = 0;
};

struct CanvasBlock {
  bool hasBlock = false;
  std::string fadeExpression;
  uint32_t fadeLine = 0;
};

struct Program {
  std::string effectName;
  std::vector<PaletteDeclaration> palettes;
  std::vector<SpriteDeclaration> sprites;
  std::vector<TextDeclaration> texts;
  std::vector<LayerDeclaration> layers;
  std::vector<ForLoopStatement> forLoops;
  // Heap-allocated to keep the parser's stack frame small on the device.
  std::unique_ptr<ClockBlock> clockBlock;
  std::unique_ptr<CanvasBlock> canvasBlock;
  Program() : clockBlock(new ClockBlock()), canvasBlock(new CanvasBlock()) {}
};

}  // namespace lamp::live::dsl
