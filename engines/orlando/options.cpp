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

#include "common/config-manager.h"
#include "common/translation.h"
#include "common/ustr.h"
#include "common/util.h"

#include "gui/ThemeEval.h"
#include "gui/widget.h"

#include "orlando/options.h"

namespace Orlando {

// The original options screen uses a slider with a logical range of 0..6.
// Its thumb moves continuously over a 170 pixel wide track, so use that as
// the widget's internal range and round back to the original values.
static const int kWalkSpeedMin = 0;
static const int kWalkSpeedMax = 6;
static const int kWalkSpeedDefault = 1;
static const int kWalkSpeedSliderSteps = 170;

OrlandoOptionsWidget::OrlandoOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain) :
		OptionsContainerWidget(boss, name, "OrlandoGameOptionsDialog", domain),
		_easyVersionCheckbox(nullptr), _walkSpeedSlider(nullptr), _walkSpeedValue(nullptr) {
	_easyVersionCheckbox = new GUI::CheckboxWidget(widgetsBoss(), "OrlandoGameOptionsDialog.EasyVersion",
		_("Easy version"), _("Director's Cut easy difficulty (only applies to new games)"));

	GUI::StaticTextWidget *text = new GUI::StaticTextWidget(widgetsBoss(), "OrlandoGameOptionsDialog.WalkSpeedLabel", _("Walk speed:"));
	text->setAlign(Graphics::TextAlign::kTextAlignEnd);

	_walkSpeedSlider = new GUI::SliderWidget(widgetsBoss(), "OrlandoGameOptionsDialog.WalkSpeed",
		_("Adjusts Jack's walking speed. The default value matches the original game."), kWalkSpeedChanged);
	_walkSpeedSlider->setMinValue(kWalkSpeedMin);
	_walkSpeedSlider->setMaxValue(kWalkSpeedSliderSteps);

	_walkSpeedValue = new GUI::StaticTextWidget(widgetsBoss(), "OrlandoGameOptionsDialog.WalkSpeedValue", Common::U32String());
	_walkSpeedValue->setFlags(GUI::WIDGET_CLEARBG);
}

void OrlandoOptionsWidget::load() {
	_easyVersionCheckbox->setState(ConfMan.getBool("easy", _domain));

	int walkSpeed = kWalkSpeedDefault;
	if (ConfMan.hasKey("orlando_walk_speed", _domain))
		walkSpeed = ConfMan.getInt("orlando_walk_speed", _domain);

	walkSpeed = CLIP(walkSpeed, kWalkSpeedMin, kWalkSpeedMax);

	_walkSpeedSlider->setValue(walkSpeed * kWalkSpeedSliderSteps / kWalkSpeedMax);
	updateWalkSpeedValue();
}

bool OrlandoOptionsWidget::save() {
	ConfMan.setBool("easy", _easyVersionCheckbox->getState(), _domain);
	ConfMan.setInt("orlando_walk_speed", getWalkSpeedValue(), _domain);
	return true;
}

void OrlandoOptionsWidget::defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const {
	layouts.addDialog(layoutName, overlayedLayout)
		.addLayout(GUI::ThemeLayout::kLayoutVertical, 5)
			.addPadding(0, 0, 0, 0)
			.addWidget("EasyVersion", "Checkbox")
			.addLayout(GUI::ThemeLayout::kLayoutHorizontal, 12)
				.addPadding(0, 0, 0, 0)
				.addWidget("WalkSpeedLabel", "OptionsLabel")
				.addWidget("WalkSpeed", "Slider")
				.addWidget("WalkSpeedValue", "ShortOptionsLabel")
			.closeLayout()
		.closeLayout()
	.closeDialog();
}

void OrlandoOptionsWidget::handleCommand(GUI::CommandSender *sender, uint32 cmd, uint32 data) {
	switch (cmd) {
	case kWalkSpeedChanged:
		updateWalkSpeedValue();
		break;
	default:
		GUI::OptionsContainerWidget::handleCommand(sender, cmd, data);
		break;
	}
}

int OrlandoOptionsWidget::getWalkSpeedValue() const {
	const int sliderValue = _walkSpeedSlider->getValue();
	return (sliderValue * kWalkSpeedMax + kWalkSpeedSliderSteps / 2) / kWalkSpeedSliderSteps;
}

void OrlandoOptionsWidget::updateWalkSpeedValue() {
	_walkSpeedValue->setLabel(Common::String::format("%d", getWalkSpeedValue()));
}

} // End of namespace Orlando
