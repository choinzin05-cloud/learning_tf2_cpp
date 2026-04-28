#include <chrono>
#include <cstring>
#include <functional>
#include <memory>

#include "geometry_msgs/msg/point_stamped.hpp"
#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "turtlesim/msg/pose.hpp"
#include "turtlesim/srv/spawn.hpp"

using namespace std::chrono_literals;

class PointPublisher : public rclcpp::Node
{
public:
  PointPublisher()
  : Node("turtle_tf2_message_broadcaster"),
    spawn_requested_(false),
    turtle_spawned_(false)
  {
    // Create a client to spawn turtle3
    spawner_ = this->create_client<turtlesim::srv::Spawn>("spawn");

    // Publish velocity command to make turtle3 move in a circle
    velocity_publisher_ =
      this->create_publisher<geometry_msgs::msg::Twist>("/turtle3/cmd_vel", 10);

    // Publish turtle3 position as PointStamped
    point_publisher_ =
      this->create_publisher<geometry_msgs::msg::PointStamped>(
        "/turtle3/turtle_point_stamped", 10);

    // Subscribe to turtle3 pose
    pose_subscription_ =
      this->create_subscription<turtlesim::msg::Pose>(
        "/turtle3/pose",
        10,
        std::bind(&PointPublisher::handle_turtle_pose, this, std::placeholders::_1));

    // Check spawn service every second
    timer_ = this->create_wall_timer(
      1s,
      std::bind(&PointPublisher::on_timer, this));
  }

private:
  void on_timer()
  {
    if (turtle_spawned_) {
      return;
    }

    if (!spawner_->service_is_ready()) {
      RCLCPP_INFO(this->get_logger(), "Service is not ready");
      return;
    }

    if (!spawn_requested_) {
      auto request = std::make_shared<turtlesim::srv::Spawn::Request>();
      request->name = "turtle3";
      request->x = 4.0;
      request->y = 2.0;
      request->theta = 0.0;

      spawn_requested_ = true;

      spawner_->async_send_request(
        request,
        [this](rclcpp::Client<turtlesim::srv::Spawn>::SharedFuture future) {
          auto result = future.get();

          if (std::strcmp(result->name.c_str(), "turtle3") == 0) {
            turtle_spawned_ = true;
            RCLCPP_INFO(
              this->get_logger(),
              "Successfully spawned %s",
              result->name.c_str());
          } else {
            RCLCPP_ERROR(this->get_logger(), "Service callback result mismatch");
          }
        });
    } else {
      RCLCPP_INFO(this->get_logger(), "Spawn request has been sent");
    }
  }

  void handle_turtle_pose(const turtlesim::msg::Pose::SharedPtr msg)
  {
    if (!turtle_spawned_) {
      return;
    }

    // Make turtle3 move in a circle
    geometry_msgs::msg::Twist vel_msg;
    vel_msg.linear.x = 1.0;
    vel_msg.angular.z = 1.0;
    velocity_publisher_->publish(vel_msg);

    // Publish turtle3 position as PointStamped in world frame
    geometry_msgs::msg::PointStamped point_msg;
    point_msg.header.stamp = this->get_clock()->now();
    point_msg.header.frame_id = "world";
    point_msg.point.x = msg->x;
    point_msg.point.y = msg->y;
    point_msg.point.z = 0.0;

    point_publisher_->publish(point_msg);
  }

  bool spawn_requested_;
  bool turtle_spawned_;

  rclcpp::Client<turtlesim::srv::Spawn>::SharedPtr spawner_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr velocity_publisher_;
  rclcpp::Publisher<geometry_msgs::msg::PointStamped>::SharedPtr point_publisher_;
  rclcpp::Subscription<turtlesim::msg::Pose>::SharedPtr pose_subscription_;
};

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<PointPublisher>());
  rclcpp::shutdown();
  return 0;
}
