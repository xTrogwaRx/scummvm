/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source code.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 */

#ifndef ORLANDO_OPTIONS_H
#define ORLANDO_OPTIONS_H

#include "common/str.h"

#include "gui/widget.h"

namespace GUI {
class SliderWidget;
class StaticTextWidget;
class ThemeEval;
}

namespace Orlando {

/** Game-specific options shown in the ScummVM game options dialog. */
class OrlandoOptionsWidget : public GUI::OptionsContainerWidget {
public:
	OrlandoOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain);

	void load() override;
	bool save() override;

protected:
	void defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const override;
	void handleCommand(GUI::CommandSender *sender, uint32 cmd, uint32 data) override;

private:
	enum {
		kWalkSpeedChanged = 'wspd'
	};

	GUI::CheckboxWidget *_easyVersionCheckbox;
	GUI::SliderWidget *_walkSpeedSlider;
	GUI::StaticTextWidget *_walkSpeedValue;

	int getWalkSpeedValue() const;
	void updateWalkSpeedValue();
};

} // End of namespace Orlando

#endif
