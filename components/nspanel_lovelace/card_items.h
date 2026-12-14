#pragma once

#include "card_base.h"
#include "entity.h"
#include "page_item_visitor.h"
#include <memory>
#include <stdint.h>
#include <string>

namespace esphome {
namespace nspanel_lovelace {

/*
 * =============== GridCardEntityItem ===============
 */

class GridCardEntityItem : public CardItem {
public:
  GridCardEntityItem(const std::string &uuid, std::shared_ptr<Entity> entity);
  GridCardEntityItem(
      const std::string &uuid, std::shared_ptr<Entity> entity, 
      const std::string &display_name);
  // virtual ~GridCardEntityItem() {}

  void accept(PageItemVisitor& visitor) override;

protected:
  std::string &render_(std::string &buffer) override;
};

/*
 * =============== EntitiesCardEntityItem ===============
 */

class EntitiesCardEntityItem :
    public CardItem,
    public PageItem_Value {
public:
  EntitiesCardEntityItem(const std::string &uuid, std::shared_ptr<Entity> entity);
  EntitiesCardEntityItem(
      const std::string &uuid, std::shared_ptr<Entity> entity,
      const std::string &display_name);
  // virtual ~EntitiesCardEntityItem() {}

  void accept(PageItemVisitor& visitor) override;
  
  void on_entity_attribute_change(ha_attr_type attr, const psram_string &value) override;

  const std::string &get_value() const { return this->value_; }
  // number of decimals for numeric states, -1 = show state as received
  void set_precision(int8_t precision) { this->precision_ = precision; }

protected:
  int8_t precision_ = -1;

  static void state_generic_fn(StatefulPageItem *me);
  static void state_on_off_fn(StatefulPageItem *me);
  static void state_button_fn(StatefulPageItem *me);
  static void state_scene_fn(StatefulPageItem *me);
  static void state_script_fn(StatefulPageItem *me);
  static void state_timer_fn(StatefulPageItem *me);
  static void state_cover_fn(StatefulPageItem *me);
  static void state_climate_fn(StatefulPageItem *me);
  static void state_number_fn(StatefulPageItem *me);
  static void state_lock_fn(StatefulPageItem *me);
  static void state_weather_fn(StatefulPageItem *me);
  static void state_sun_fn(StatefulPageItem *me);
  static void state_vacuum_fn(StatefulPageItem *me);
  static void state_translate_fn(StatefulPageItem *me);

  void set_on_state_callback_(const char *type) override;

  // output: type~internalName~icon~iconColor~displayName~value
  std::string &render_(std::string &buffer) override;
  uint16_t get_render_buffer_reserve_() const override;
};

/*
 * =============== ScreensaverEntityItem ===============
 */

class ScreensaverEntityItem : public EntitiesCardEntityItem {
public:
  using EntitiesCardEntityItem::EntitiesCardEntityItem;

protected:
  // output: ~~icon~iconColor~displayName~value
  std::string &render_(std::string &buffer) override;
};

/*
 * =============== PowerCardItem ===============
 */

enum class power_item_role : uint8_t {
  // one of the 6 slots around the edge of the card
  outer,
  // the centre slot: icon, name and value
  center,
  // the value shown above the centre icon
  center_value,
  // the value shown above an outer item's icon, in place of its name
  upper_value,
};

class PowerCardItem :
    public CardItem,
    public PageItem_Value {
public:
  PowerCardItem(const std::string &uuid, std::shared_ptr<Entity> entity);
  PowerCardItem(
      const std::string &uuid, std::shared_ptr<Entity> entity,
      const std::string &display_name);
  PowerCardItem(
      const std::string &uuid, std::shared_ptr<Entity> entity,
      const std::string &display_name, power_item_role role);

  void accept(PageItemVisitor& visitor) override;

  void on_entity_attribute_change(ha_attr_type attr, const psram_string &value) override;

  // The configured color is the 'active' color, the icon is
  // shown in COLOR_INACTIVE when there is no power flowing.
  void set_icon_color(const uint16_t color) override;
  void set_icon_color(const std::array<uint8_t, 3> rgb) override;

  // Derive the speed from the power value (W or kW only).
  // inverted: positive power moves the dot from the centre towards the item
  void set_speed_auto(bool inverted);
  // Always use this speed (-120 to 120).
  void set_speed_fixed(int8_t speed);
  // The HMI moves the dot in opposite directions in slots 1-3 and 4-6,
  // so the card reverses slots 1-3 to keep 'positive = towards the centre'.
  void set_flow_reversed(bool reversed);

  // Show this entity's value above the icon instead of the name
  // (outer items only), e.g. a battery's state of charge.
  void set_secondary_entity(const std::shared_ptr<Entity> &entity);
  bool has_secondary_entity(const std::string &entity_id) const;

  // positive: towards the centre, negative: away from the centre
  int16_t get_speed() const { return this->speed_; }

  // Also re-renders when the secondary value has changed
  const std::string &render() override;
  void set_render_invalid() override;

  // rgb565 grey shown when power == 0
  static constexpr uint16_t COLOR_INACTIVE = 33808u; // #808080
  // The HMI clamps the speed to -120..120
  static constexpr int16_t SPEED_MAX = 120;

protected:
  enum class speed_mode : uint8_t { auto_, auto_inverted, fixed };

  power_item_role role_ = power_item_role::outer;
  speed_mode speed_mode_ = speed_mode::auto_;
  int8_t speed_fixed_ = 0;
  int16_t speed_ = 0;
  bool is_active_ = false;
  bool flow_reversed_ = false;
  std::unique_ptr<PowerCardItem> secondary_item_;
  // the entity's unit_of_measurement (value_postfix_ is the displayed unit)
  std::string unit_;

  static void state_power_fn(StatefulPageItem *me);
  void set_on_state_callback_(const char *type) override;
  void update_icon_color_();

  // outer: ~~icon~iconColor~displayName~value~speed
  //        (displayName is the secondary value when one is set)
  // center: text~~icon~iconColor~displayName~value~
  // center_value: text~~~~~value~
  // upper_value: value
  std::string &render_(std::string &buffer) override;
  uint16_t get_render_buffer_reserve_() const override;
};

} // namespace nspanel_lovelace
} // namespace esphome