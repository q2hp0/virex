# geo

pure-virex geo recipes over the existing geodesic and geohash natives.
import with `--include stdlib/geo/src` and `import "geo.vx";`.

coordinates are latitude and longitude in degrees. distances are meters unless
the name says `km`, and bearings are degrees clockwise from north.

## functions

- `geo_distance_m` and `geo_distance_km` measure between two points.
- `geo_bearing_deg` returns the initial bearing.
- `geo_destination_point` and `geo_midpoint_point` return lat/lon maps.
- `geo_bbox(lat, lon, radius_m)` builds a bounding box map.
- `geo_valid_point(lat, lon)` checks coordinate ranges.
- `geo_hash`, `geo_unhash`, `geo_hash_bbox` and `geo_hash_neighbors` wrap
  geohash operations.
- `geo_inside_bbox(lat, lon, box)` checks a decoded point against a box.
- `geo_bbox_width_deg(box)` returns the longitude span.
- `geo_compass(bearing)` maps a bearing to eight cardinal names.

## limits

geodesic results use the native earth radius. bounding boxes near the poles or
the date line can wrap; `geo_inside_bbox` does not implement antimeridian
splitting. geohash precision is limited by the native encoder.
