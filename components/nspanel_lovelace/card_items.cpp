#include "card_items.h"

#include "config.h"
#include "card_base.h"
#include "defines.h"
#include "helpers.h"
#include "translations.h"
#include "types.h"
#include <type_traits>
#include <cstdlib>
#include "esphome/core/helpers.h"
// ESPHome 2026.11 no longer pulls alloc_helpers.h in through helpers.h
#if __has_include("esphome/core/alloc_helpers.h")
#include "esphome/core/alloc_helpers.h"
#endif

namespace esphome {
namespace nspanel_lovelace {

/*
 * =============== GridCardEntityItem ===============
 */

GridCardEntityItem::GridCardEntityItem(
    const std::string &uuid, std::shared_ptr<Entity> entity) : 
    CardItem(uuid, std::move(entity)) {
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

GridCardEntityItem::GridCardEntityItem(
    const std::string &uuid, std::shared_ptr<Entity> entity, 
    const std::string &display_name) : 
    CardItem(uuid, std::move(entity), display_name) {
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

void GridCardEntityItem::accept(PageItemVisitor& visitor) { visitor.visit(*this); }

std::string &GridCardEntityItem::render_(std::string &buffer) {
  const icon_char_t *orig_icon = this->icon_value_;
  bool restore = false;
  std::string temp_val;
  
  if (this->entity_->is_type(entity_type::sensor) && !this->icon_value_overridden_) {
    temp_val = this->entity_->get_state();
    
    char *endptr = nullptr;
    float f_val = std::strtof(temp_val.c_str(), &endptr);
    if (endptr != temp_val.c_str()) {
      char formatted[16];
      if (this->get_parent_page() != nullptr && this->get_parent_page()->is_type(page_type::cardGrid2)) {
        std::snprintf(formatted, sizeof(formatted), "%.0f", f_val);
      } else {
        std::snprintf(formatted, sizeof(formatted), "%.1f", f_val);
      }
      temp_val = formatted;
    }
    
    if (temp_val.length() > 4) {
      temp_val = temp_val.substr(0, 4);
    }
    if (!temp_val.empty() && temp_val.back() == '.') {
      temp_val.pop_back();
    }
    
    if (this->get_parent_page() != nullptr && this->get_parent_page()->is_type(page_type::cardGrid2)) {
      temp_val.append("¬2");
    } else {
      temp_val.append("¬3");
    }
    
    this->icon_value_ = reinterpret_cast<const icon_char_t *>(temp_val.c_str());
    restore = true;
  }

  CardItem::render_(buffer);

  if (restore) {
    this->icon_value_ = orig_icon;
  }
  return buffer;
}

/*
 * =============== EntitiesCardEntityItem ===============
 */

EntitiesCardEntityItem::EntitiesCardEntityItem(
    const std::string &uuid, std::shared_ptr<Entity> entity) :
    CardItem(uuid, std::move(entity)), PageItem_Value(this) {
  // todo: fix this - needs to be called to ensure overloaded set_on_state_callback_ is called
  this->on_entity_type_change(this->get_type());
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

EntitiesCardEntityItem::EntitiesCardEntityItem(
    const std::string &uuid, std::shared_ptr<Entity> entity,
    const std::string &display_name) :
    CardItem(uuid, std::move(entity), display_name),
    PageItem_Value(this) {
  // todo: fix this - needs to be called to ensure overloaded set_on_state_callback_ is called
  this->on_entity_type_change(this->get_type());
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

void EntitiesCardEntityItem::accept(PageItemVisitor& visitor) { visitor.visit(*this); }

void EntitiesCardEntityItem::on_entity_attribute_change(
    ha_attr_type attr, const psram_string &value) {
  StatefulPageItem::on_entity_attribute_change(attr, value);

  if (attr == ha_attr_type::unit_of_measurement) {
    this->set_value_postfix(std::string(value.c_str(), value.size()));
    return;
  }

  // Sometimes attribute changes also require updating the state for certain
  // entity types seen below
  if (!this->on_state_callback_) return;

  if (this->is_type(entity_type::cover)) {
    if (attr == ha_attr_type::current_position) {
      // this is a cheat/shortcut to avoid state change spamming
      if (!value.empty() && value != "100" && value != "0") {
        return;
      }
    }
  } else if (this->is_type(entity_type::climate)) {
    // Only these two attributes affect the visual output
    // so avoid the state callback for anything else
    if (attr != ha_attr_type::temperature &&
        attr != ha_attr_type::current_temperature) {
      return;
    }
  } else if (
      this->is_type(entity_type::number) ||
      this->is_type(entity_type::input_number)) {
    if (attr != ha_attr_type::min &&
        attr != ha_attr_type::max) {
      return;
    }
  } else if (this->is_type(entity_type::weather)) {
    if (attr != ha_attr_type::temperature &&
        attr != ha_attr_type::temperature_unit) {
      return;
    }
  } else if (this->is_type(entity_type::media_player)) {
    // All attribute updates effect render output for this entity
  } else {
    // Any entity type not mentioned above doesn't need re-rendering
    return;
  }

  this->on_state_callback_(this);
  this->set_render_invalid();
}

void EntitiesCardEntityItem::state_generic_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  if (me_->precision_ >= 0) {
    const auto &state = me_->get_state();
    char *end = nullptr;
    float value = strtof(state.c_str(), &end);
    if (end != state.c_str() && *end == '\0') {
      me_->value_ = esphome::str_snprintf("%.*f", 16, me_->precision_, value);
      return;
    }
  }
  me_->value_ = get_translation(me_->get_state());
}

void EntitiesCardEntityItem::state_on_off_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  me_->value_ = (me_->is_state(entity_state::on) ? "1" : "0");
  StatefulPageItem::state_on_off_fn(me);
}

void EntitiesCardEntityItem::state_button_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  // frontend.ui.card.button.press
  me_->value_ = get_translation(translation_item::press);
}

void EntitiesCardEntityItem::state_scene_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  me_->value_ = get_translation(translation_item::activate);
}

void EntitiesCardEntityItem::state_script_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  me_->value_ = get_translation(translation_item::run);
}

void EntitiesCardEntityItem::state_timer_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  auto &state = me_->get_entity()->get_state();
  // backend.component.timer.state
  me_->value_ = get_translation(state);
}

void EntitiesCardEntityItem::state_cover_fn(StatefulPageItem *me) {
  StatefulPageItem::state_cover_fn(me);
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);

  std::array<const icon_char_t *, 4> cover_icons{};
  bool cover_icons_found = try_get_value(COVER_MAP,
    cover_icons,
    me_->get_attribute(ha_attr_type::device_class),
    entity_cover_type::window);
  auto &position_str = me_->get_attribute(
    ha_attr_type::current_position);
  auto &supported_features_str = me_->get_attribute(
    ha_attr_type::supported_features);

  uint8_t position = 0;
  uint8_t supported_features = 0;
  bool icon_up_status = false;
  bool icon_stop_status = false;
  bool icon_down_status = false;

  me_->value_.clear();

  if (!position_str.empty()) {
    position = str_to_int(position_str);
  }
  if (!supported_features_str.empty()) {
    supported_features = str_to_int(supported_features_str);
  }

  // see: https://github.com/home-assistant/core/blob/dev/homeassistant/components/cover/__init__.py#L112
  // OPEN
  if (supported_features & 0b1) {
    if (position != 100 && !((me_->is_state(entity_state::open) ||
        me_->is_state(entity_state::unknown)) &&
        position_str.empty())) {
      icon_up_status = true;
    }
    if (cover_icons_found)
      me_->value_.append(CHAR8_CAST(cover_icons.at(2)));
  }
  me_->value_.append(1, '|');
  // STOP
  if (supported_features & 0b1000) {
    icon_stop_status = !me_->is_state(entity_state::unknown);
    me_->value_.append(CHAR8_CAST(icon_t::stop));
  }
  me_->value_.append(1, '|');
  // CLOSE
  if (supported_features & 0b10) {
    if (position != 0 && !((me_->is_state(entity_state::closed) ||
        me_->is_state(entity_state::unknown)) &&
        position_str.empty())) {
      icon_down_status = true;
    }
    if (cover_icons_found)
      me_->value_.append(CHAR8_CAST(cover_icons.at(3)));
  }
  me_->value_
    .append(1, '|')
    .append(icon_up_status ? generic_type::enable : generic_type::disable)
    .append(1, '|')
    .append(icon_stop_status ? generic_type::enable : generic_type::disable)
    .append(1, '|')
    .append(icon_down_status ? generic_type::enable : generic_type::disable);
}

void EntitiesCardEntityItem::state_climate_fn(StatefulPageItem *me) {
  StatefulPageItem::state_climate_fn(me);
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);

  // backend.component.climate.state
  me_->value_.assign(get_translation(me_->get_state()));
  if (me_->is_state(entity_state::unknown)) return;
  
  auto temp_unit = Configuration::get_temperature_unit_str();
  auto temp = me_->get_attribute(ha_attr_type::temperature);
  if (!temp.empty()) {
    me_->value_.append(1, ' ').append(temp).append(temp_unit);
  }
  me_->value_.append("\r\n")
    .append(get_translation(translation_item::currently)).append(": ")
    .append(me_->get_attribute(ha_attr_type::current_temperature))
    .append(temp_unit);
}

void EntitiesCardEntityItem::state_number_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  auto &state = me_->get_entity()->get_state();
  auto min = me_->get_attribute(ha_attr_type::min, "0");
  auto max = me_->get_attribute(ha_attr_type::max, "100");
  
  me_->value_.assign(state)
    .append(1, '|').append(min)
    .append(1, '|').append(max);
}

void EntitiesCardEntityItem::state_lock_fn(StatefulPageItem *me) {
  StatefulPageItem::state_lock_fn(me);
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  me_->value_ = get_translation(me_->is_state(entity_state::unlocked) ?
    translation_item::lock : translation_item::unlock);
}

void EntitiesCardEntityItem::state_weather_fn(StatefulPageItem *me) {
  StatefulPageItem::state_weather_fn(me);
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  auto temperature = me_->get_attribute(
    ha_attr_type::temperature, "0");
  auto temperature_unit = me_->get_attribute(
    ha_attr_type::temperature_unit,
    Configuration::get_temperature_unit_str().c_str());
  
  me_->value_.assign(temperature).append(temperature_unit);
}

void EntitiesCardEntityItem::state_sun_fn(StatefulPageItem *me) {
  StatefulPageItem::state_sun_fn(me);
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  // backend.component.sun.state
  me_->value_ = get_translation(me_->get_state());
}

void EntitiesCardEntityItem::state_vacuum_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  me_->value_ = get_translation(me_->is_state(entity_state::docked) ?
    translation_item::start_cleaning : translation_item::return_to_base);
}

void EntitiesCardEntityItem::state_translate_fn(StatefulPageItem *me) {
  auto me_ = static_cast<EntitiesCardEntityItem*>(me);
  // Firstly try to find a match for a specific entity type, then
  // find a match for the generic state, otherwise use the raw state value
  const char *ret;
  std::string key = me->get_type();
  key.append(1, '.').append(me_->get_state());
  if (!try_get_value(TRANSLATION_MAP, ret, key)) {
    if (!try_get_value(TRANSLATION_MAP, ret, me_->get_state())) {
      me_->value_ = me_->get_state();
      return;
    }
  }
  me_->value_ = ret;
}

void EntitiesCardEntityItem::set_on_state_callback_(const char *type) {
  if (type == entity_type::light ||
      type == entity_type::switch_ ||
      type == entity_type::input_boolean ||
      type == entity_type::automation ||
      type == entity_type::fan) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_on_off_fn;
  } else if (
      type == entity_type::button ||
      type == entity_type::input_button ||
      type == entity_type::navigate) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_button_fn;
  } else if (type == entity_type::scene) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_scene_fn;
  } else if (
      type == entity_type::script ||
      type == entity_type::service) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_script_fn;
  } else if (type == entity_type::timer) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_timer_fn;
  } else if (type == entity_type::cover) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_cover_fn;
  } else if (type == entity_type::climate) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_climate_fn;
  } else if (
      type == entity_type::number ||
      type == entity_type::input_number) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_number_fn;
  } else if (type == entity_type::lock) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_lock_fn;
  } else if (type == entity_type::weather) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_weather_fn;
  } else if (type == entity_type::sun) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_sun_fn;
  } else if (type == entity_type::vacuum) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_vacuum_fn;
  } else if (
      type == entity_type::person ||
      type == entity_type::alarm_control_panel ||
      type == entity_type::binary_sensor) {
    this->on_state_callback_ = EntitiesCardEntityItem::state_translate_fn;
  } else {
    this->on_state_callback_ = EntitiesCardEntityItem::state_generic_fn;
  }
}

std::string &EntitiesCardEntityItem::render_(std::string &buffer) {
  CardItem::render_(buffer);
  return PageItem_Value::render_(buffer);
}

uint16_t EntitiesCardEntityItem::get_render_buffer_reserve_() const {
  // try to guess the required size of the buffer to reduce heap fragmentation
  return CardItem::get_render_buffer_reserve_() +
         this->value_.length() + this->value_postfix_.length() + 2;
}

/*
 * =============== ScreensaverEntityItem ===============
 */

std::string &ScreensaverEntityItem::render_(std::string &buffer) {
  // skip: type,internalName
  buffer.append(2, SEPARATOR);
  PageItem_Icon::render_(buffer).append(1, SEPARATOR);
  PageItem_DisplayName::render_(buffer).append(1, SEPARATOR);
  return PageItem_Value::render_(buffer);
}

/*
 * =============== PowerCardItem ===============
 */

PowerCardItem::PowerCardItem(
    const std::string &uuid, std::shared_ptr<Entity> entity) :
    CardItem(uuid, std::move(entity)), PageItem_Value(this) {
  this->icon_default_value_ = icon_t::flash;
  this->icon_value_ = icon_t::flash;
  this->on_entity_type_change(this->get_type());
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

PowerCardItem::PowerCardItem(
    const std::string &uuid, std::shared_ptr<Entity> entity,
    const std::string &display_name) :
    PowerCardItem(uuid, std::move(entity), display_name, power_item_role::outer) {}

PowerCardItem::PowerCardItem(
    const std::string &uuid, std::shared_ptr<Entity> entity,
    const std::string &display_name, power_item_role role) :
    CardItem(uuid, std::move(entity), display_name), PageItem_Value(this),
    role_(role) {
  this->icon_default_value_ = icon_t::flash;
  this->icon_value_ = icon_t::flash;
  this->on_entity_type_change(this->get_type());
  this->render_buffer_.reserve(this->get_render_buffer_reserve_());
}

void PowerCardItem::accept(PageItemVisitor& visitor) { visitor.visit(*this); }

void PowerCardItem::on_entity_attribute_change(
    ha_attr_type attr, const psram_string &value) {
  StatefulPageItem::on_entity_attribute_change(attr, value);
  if (attr == ha_attr_type::unit_of_measurement) {
    this->unit_.assign(value);
    this->value_postfix_.assign(value);
    if (this->on_state_callback_) {
      this->on_state_callback_(this);
      this->set_render_invalid();
    }
  }
}

void PowerCardItem::set_icon_color(const uint16_t color) {
  this->icon_default_color_ = color;
  this->icon_color_overridden_ = true;
  this->update_icon_color_();
}

void PowerCardItem::set_icon_color(const std::array<uint8_t, 3> rgb) {
  this->set_icon_color(rgb_dec565(rgb[0], rgb[1], rgb[2]));
}

void PowerCardItem::update_icon_color_() {
  this->icon_color_ =
      this->is_active_ ? this->icon_default_color_ : COLOR_INACTIVE;
  this->set_render_invalid();
}

void PowerCardItem::set_speed_auto(bool inverted) {
  this->speed_mode_ = inverted ? speed_mode::auto_inverted : speed_mode::auto_;
  if (this->on_state_callback_) {
    this->on_state_callback_(this);
  }
  this->set_render_invalid();
}

void PowerCardItem::set_speed_fixed(int8_t speed) {
  this->speed_mode_ = speed_mode::fixed;
  this->speed_fixed_ = speed;
  if (this->on_state_callback_) {
    this->on_state_callback_(this);
  }
  this->set_render_invalid();
}

void PowerCardItem::set_flow_reversed(bool reversed) {
  if (this->flow_reversed_ == reversed) return;
  this->flow_reversed_ = reversed;
  this->set_render_invalid();
}

void PowerCardItem::set_secondary_entity(
    const std::shared_ptr<Entity> &entity) {
  this->secondary_item_ = std::make_unique<PowerCardItem>(
      this->uuid_ + "_2", entity, "", power_item_role::upper_value);
  this->set_render_invalid();
}

bool PowerCardItem::has_secondary_entity(const std::string &entity_id) const {
  return this->secondary_item_ &&
      this->secondary_item_->get_entity_id() == entity_id;
}

const std::string &PowerCardItem::render() {
  // The secondary item only invalidates itself when its entity changes
  if (this->secondary_item_ && this->secondary_item_->get_render_invalid()) {
    this->render_invalid_ = true;
  }
  return CardItem::render();
}

void PowerCardItem::set_render_invalid() {
  CardItem::set_render_invalid();
  if (this->secondary_item_) {
    this->secondary_item_->set_render_invalid();
  }
}

void PowerCardItem::state_power_fn(StatefulPageItem *me) {
  auto me_ = static_cast<PowerCardItem*>(me);
  const auto &state = me_->get_state();
  const auto &unit = me_->unit_;
  // state_power_fn may show a value in a different unit (W for 0.5 kW)
  me_->value_postfix_ = unit;

  bool available = !(state == entity_state::unknown ||
                     state == entity_state::unavailable);
  bool is_number = false;
  float val = 0.0f;
  if (available) {
    char *end = nullptr;
    val = std::strtof(state.c_str(), &end);
    is_number = (end != state.c_str() && *end == '\0');
  }
  float abs_val = val < 0.0f ? -val : val;

  // Only power (W, kW) has a flow rate. Energy (Wh, kWh) is a running
  // total, so it must not drive the speed.
  float auto_speed = 0.0f;
  char buf[16];
  if (!available) {
    me_->value_ = "-";
    me_->is_active_ = false;
  } else if (!is_number) {
    me_->value_ = state;
    me_->is_active_ = false;
  } else if (unit.starts_with("W")) {
    if (abs_val >= 1000.0f) {
      snprintf(buf, sizeof(buf), "%.1f", val / 1000.0f);
      me_->value_.assign(buf).append(1, 'k');
    } else {
      snprintf(buf, sizeof(buf), "%.0f", val);
      me_->value_.assign(buf);
    }
    me_->is_active_ = (abs_val >= 1.0f);
    if (unit == "W") auto_speed = val / 20.0f;
  } else if (unit.starts_with("kW")) {
    if (abs_val < 1.0f) {
      // as whole watts (530W), like the W sensors, instead of 0.53kW
      snprintf(buf, sizeof(buf), "%.0f", val * 1000.0f);
      me_->value_postfix_ = unit.substr(1);
    } else {
      snprintf(buf, sizeof(buf), "%.2f", val);
    }
    me_->value_.assign(buf);
    // 1 W, so 0.5 kW is still active
    me_->is_active_ = (abs_val >= 0.001f);
    if (unit == "kW") auto_speed = val * 50.0f;
  } else if (unit == "%") {
    // e.g. a battery's state of charge: the text boxes are narrow
    // and a state like 74.260038513 doesn't fit
    snprintf(buf, sizeof(buf), "%.0f", val);
    me_->value_.assign(buf);
    me_->is_active_ = (abs_val >= 1.0f);
  } else {
    me_->value_ = state;
    me_->is_active_ = (abs_val >= 1.0f);
  }

  int16_t speed = 0;
  switch (me_->speed_mode_) {
  case speed_mode::fixed:
    speed = available ? me_->speed_fixed_ : 0;
    break;
  case speed_mode::auto_inverted:
    auto_speed = -auto_speed;
    [[fallthrough]];
  case speed_mode::auto_:
    // clamp before casting, a float outside the int16_t range is UB
    if (auto_speed > SPEED_MAX) auto_speed = SPEED_MAX;
    else if (auto_speed < -SPEED_MAX) auto_speed = -SPEED_MAX;
    speed = static_cast<int16_t>(auto_speed);
    break;
  }
  me_->speed_ = speed;

  me_->update_icon_color_();
}

void PowerCardItem::set_on_state_callback_(const char *type) {
  this->on_state_callback_ = PowerCardItem::state_power_fn;
}

std::string &PowerCardItem::render_(std::string &buffer) {
  switch (this->role_) {
  case power_item_role::center_value:
    // format: text~internalName~icon~iconColor~displayName~value~
    // skip: internalName,icon,iconColor,displayName (ignored)
    buffer.append(entity_render_type::text).append(5, SEPARATOR);
    return PageItem_Value::render_(buffer).append(1, SEPARATOR);

  case power_item_role::upper_value:
    // format: value
    return PageItem_Value::render_(buffer);

  case power_item_role::center:
    // format: text~internalName~icon~iconColor~displayName~value~
    // skip: internalName (ignored)
    buffer.append(entity_render_type::text).append(2, SEPARATOR);
    PageItem_Icon::render_(buffer).append(1, SEPARATOR);
    PageItem_DisplayName::render_(buffer).append(1, SEPARATOR);
    return PageItem_Value::render_(buffer).append(1, SEPARATOR);

  case power_item_role::outer:
  default:
    // format: text~internalName~icon~iconColor~displayName~value~speed
    // skip: type,internalName (ignored)
    buffer.append(2, SEPARATOR);
    PageItem_Icon::render_(buffer).append(1, SEPARATOR);
    // the HMI shows displayName above the icon
    if (this->secondary_item_) {
      buffer.append(this->secondary_item_->render());
    } else {
      PageItem_DisplayName::render_(buffer);
    }
    buffer.append(1, SEPARATOR);
    PageItem_Value::render_(buffer).append(1, SEPARATOR);
    return buffer.append(std::to_string(
        this->flow_reversed_ ? -this->speed_ : this->speed_));
  }
}

uint16_t PowerCardItem::get_render_buffer_reserve_() const {
  return CardItem::get_render_buffer_reserve_() + 26;
}

} // namespace nspanel_lovelace
} // namespace esphome