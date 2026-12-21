#include "zigros_examples/publisher.hpp"

#include "rclcpp/rclcpp.hpp"
#include "zigros_example_interface/msg/example.hpp"

namespace zigros_examples
{

Publisher::Publisher(rclcpp::NodeOptions options, const rclcpp::QoS & qos, int period_ms)
: node_{"publisher", options},
  publisher_{node_.create_publisher<zigros_example_interface::msg::Example>("test", qos)},
  timer_{
    rclcpp::create_timer(
      &node_, node_.get_clock(),
      rclcpp::Duration::from_seconds(static_cast<double>(period_ms) / 1000.0), [this]() {
        auto msg = zigros_example_interface::msg::Example();
        msg.time = node_.now();
        publisher_->publish(msg);
      })}
{
}
}  // namespace zigros_examples
