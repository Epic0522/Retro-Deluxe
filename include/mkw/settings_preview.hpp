#pragma once
#include <mkw/asset_loader.hpp>
#include <mkw/graphics_settings.hpp>
#include <memory>

namespace mkw {
class Renderer;
class MenuState;

// Native upper-screen samples use the same models, format and post pass as
// the race. Loads are only for the revealed Settings page; the upper pane and
// lower controls are interactive while the sample's assets arrive.
class SettingsPreview {
public:
 SettingsPreview();
 ~SettingsPreview();
 static bool active(const MenuState&);
 static GraphicsSettings values(const MenuState&);
 void request(const MenuState&,AssetPriority);
 void update(Renderer&,const MenuState&);
 void begin(Renderer&,const MenuState&);
 void prepare(Renderer&,const MenuState&);
 void draw(Renderer&,const MenuState&);
 void reset(Renderer&);
private:
 struct Impl;
 std::unique_ptr<Impl> impl_;
};
}
