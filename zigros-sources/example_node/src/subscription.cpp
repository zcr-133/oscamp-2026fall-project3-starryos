#include "zigros_examples/subscription.hpp"

#include <cstdint>

namespace zigros_examples
{

Subscription::Subscription(
  rclcpp::NodeOptions options, const rclcpp::QoS & qos, bool report_qos_events)
: node_{"subscription", options},
  client_{node_.create_client<zigros_example_interface::srv::Example>("example")}
{
  rclcpp::SubscriptionOptions sub_options;

  // QoS events are the only observable proof that the middleware really applied
  // the requested policies: a deadline miss and a policy mismatch are both
  // reported out of band, not through the message callback.
  if (report_qos_events) {
    sub_options.event_callbacks.deadline_callback =
      [this](rclcpp::QOSDeadlineRequestedInfo & info) {
        RCLCPP_INFO_STREAM(
          node_.get_logger(), "DEADLINE_MISSED total_count=" << info.total_count);
      };
    sub_options.event_callbacks.incompatible_qos_callback =
      [this](rclcpp::QOSRequestedIncompatibleQoSInfo & info) {
        RCLCPP_INFO_STREAM(
          node_.get_logger(),
          "INCOMPATIBLE_QOS total_count=" << info.total_count
                                          << " last_policy="
                                          << static_cast<int>(info.last_policy_kind));
      };
  }

  subscription_ = node_.create_subscription<zigros_example_interface::msg::Example>(
    "test", qos,
    [this](zigros_example_interface::msg::Example::ConstSharedPtr msg) {
      RCLCPP_INFO_STREAM(node_.get_logger(), "Time: " << msg->time.sec);
      if (prev_msg_) {
        auto request = std::make_shared<zigros_example_interface::srv::Example::Request>();
        request->a = msg->time;
        request->b = prev_msg_->time;
        client_->async_send_request(
          request,
          [this](rclcpp::Client<zigros_example_interface::srv::Example>::SharedFuture future) {
            if (future.valid()) {
              auto result = future.get();
              RCLCPP_INFO_STREAM(
                node_.get_logger(),
                "Service responce: " << rclcpp::Duration(result->diff).seconds());
            }
          });
      }
      prev_msg_ = msg;
    },
    sub_options);
}
}  // namespace zigros_examples
