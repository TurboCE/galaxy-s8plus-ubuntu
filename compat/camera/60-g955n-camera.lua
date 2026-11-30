-- The raw Bayer devices remain available to direct V4L2 applications.
-- WirePlumber publishes the color sources provided by g955n-camera-source.
table.insert(v4l2_monitor.rules, {
  matches = {
    { { "device.name", "equals", "v4l2_device.platform-12ca0000.csis" } },
    { { "device.name", "equals", "v4l2_device.platform-12cb0000.csis" } },
  },
  apply_properties = {
    ["device.disabled"] = true,
  },
})
