#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_POINTS 20000
#define LINE_BUF 512

typedef struct {
    double lat;
    double lng;
    double speed;
    int has_speed;
} GpsPoint;

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[--len] = '\0';
    }
    while (*s && isspace((unsigned char)*s)) {
        memmove(s, s + 1, strlen(s));
    }
}

// "Speed = 21" 또는 "21" 같은 문자열에서 숫자만 추출
static int extract_speed(char *field, double *out_speed) {
    trim_ws(field);
    char *eq = strchr(field, '=');
    char *num_str = eq ? (eq + 1) : field;
    trim_ws(num_str);

    if (*num_str == '\0') {
        return 0;
    }

    char *endptr = NULL;
    double val = strtod(num_str, &endptr);
    if (endptr == num_str) {
        return 0;
    }

    *out_speed = val;
    return 1;
}

static int parse_line(char *line, GpsPoint *pt) {
    char *c1 = strchr(line, ',');
    if (!c1) return 0;
    *c1 = '\0';

    char *lat_str = line;
    char *rest1 = c1 + 1;

    char *c2 = strchr(rest1, ',');
    char *lng_str = rest1;
    char *spd_str = NULL;

    if (c2) {
        *c2 = '\0';
        spd_str = c2 + 1;
    }

    trim_ws(lat_str);
    trim_ws(lng_str);

    char *end_lat = NULL, *end_lng = NULL;
    double lat = strtod(lat_str, &end_lat);
    double lng = strtod(lng_str, &end_lng);

    if (*lat_str == '\0' || *end_lat != '\0' || *lng_str == '\0' || *end_lng != '\0') {
        return 0;
    }

    pt->lat = lat;
    pt->lng = lng;
    pt->speed = 0.0;
    pt->has_speed = 0;

    if (spd_str && extract_speed(spd_str, &pt->speed)) {
        pt->has_speed = 1;
    }

    return 1;
}

int main(void) {
    const char *csv_path = "gpsdata.csv";
    FILE *in = fopen(csv_path, "r");
    if (!in) {
        perror("gpsdata.csv 파일을 열 수 없습니다");
        return 1;
    }

    GpsPoint *points = malloc(sizeof(GpsPoint) * MAX_POINTS);
    if (!points) {
        fclose(in);
        return 1;
    }

    char line[LINE_BUF];
    int count = 0;

    while (fgets(line, sizeof(line), in) && count < MAX_POINTS) {
        if (parse_line(line, &points[count])) {
            count++;
        }
    }
    fclose(in);

    if (count == 0) {
        printf("유효한 좌표 데이터를 읽지 못했습니다.\n");
        free(points);
        return 1;
    }

    FILE *out = fopen("map.html", "w");
    if (!out) {
        perror("map.html 생성 실패");
        free(points);
        return 1;
    }

    fprintf(out,
        "<!DOCTYPE html>\n"
        "<html>\n"
        "<head>\n"
        "  <meta charset=\"utf-8\" />\n"
        "  <title>GPS Speed 지도 뷰어</title>\n"
        "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\" />\n"
        "  <link rel=\"stylesheet\" href=\"https://unpkg.com/leaflet@1.9.4/dist/leaflet.css\" />\n"
        "  <script src=\"https://unpkg.com/leaflet@1.9.4/dist/leaflet.js\"></script>\n"
        "  <style>#map { height: 100vh; width: 100%%; margin: 0; padding: 0; }</style>\n"
        "</head>\n"
        "<body>\n"
        "  <div id=\"map\"></div>\n"
        "  <script>\n"
        "    var map = L.map('map').setView([%.6f, %.6f], 15);\n"
        "    L.tileLayer('https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png', {\n"
        "      attribution: '&copy; OpenStreetMap contributors'\n"
        "    }).addTo(map);\n\n"
        "    var latlngs = [];\n",
        points[0].lat, points[0].lng
    );

    for (int i = 0; i < count; i++) {
        fprintf(out, "    latlngs.push([%.6f, %.6f]);\n", points[i].lat, points[i].lng);
        if (points[i].has_speed) {
            fprintf(out,
                "    L.circleMarker([%.6f, %.6f], {radius: 5}).addTo(map).bindPopup('#%d | Speed: %.1f');\n",
                points[i].lat, points[i].lng, i + 1, points[i].speed
            );
        } else {
            fprintf(out,
                "    L.circleMarker([%.6f, %.6f], {radius: 5}).addTo(map).bindPopup('#%d');\n",
                points[i].lat, points[i].lng, i + 1
            );
        }
    }

    fprintf(out,
        "    var polyline = L.polyline(latlngs, {color: 'blue', weight: 3}).addTo(map);\n"
        "    map.fitBounds(polyline.getBounds());\n"
        "  </script>\n"
        "</body>\n"
        "</html>\n"
    );

    fclose(out);
    free(points);
    printf("총 %d개 지점(속도 포함)으로 map.html을 생성했습니다.\n", count);
    return 0;
}