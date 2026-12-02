#include "navigation_view_model.hpp"
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <limits>

namespace {
using aerocommand::presentation::NavigationViewModel;
using aerocommand::presentation::PositionObservation;
} // namespace

TEST_CASE("Navigation starts without a position origin or trail") {
    const NavigationViewModel model;
    CHECK(!(model.hasPosition()));
    CHECK(!(model.currentCoordinate().isValid()));
    CHECK(!(model.originCoordinate().isValid()));
    CHECK(model.aircraftId() == 0);
    CHECK(model.trailPointCount() == 0);
}

TEST_CASE("Navigation first sample establishes origin and movement preserves it") {
    NavigationViewModel model;
    model.observe({true, 7, 10, 39, 32});
    REQUIRE(model.hasPosition());
    CHECK(model.aircraftId() == 7);
    CHECK(model.currentCoordinate() == QGeoCoordinate{39, 32});
    CHECK(model.originCoordinate() == model.currentCoordinate());
    model.observe({true, 7, 11, 39.1, 32.2});
    CHECK(model.currentCoordinate() == QGeoCoordinate{39.1, 32.2});
    CHECK(model.originCoordinate() == QGeoCoordinate{39, 32});
    REQUIRE(model.trailPointCount() == 2);
    CHECK(model.trailCoordinates().first() == model.originCoordinate());
    CHECK(model.trailCoordinates().last() == model.currentCoordinate());
}

TEST_CASE("Navigation skips repeated observations and consecutive identical coordinates") {
    NavigationViewModel model;
    model.observe({true, 1, 100, 10, 20});
    model.observe({true, 1, 100, 11, 21});
    CHECK(model.currentCoordinate() == QGeoCoordinate{10, 20});
    model.observe({true, 1, 101, 10, 20});
    CHECK(model.trailPointCount() == 1);
    model.observe({true, 1, 101, 12, 22});
    CHECK(model.trailPointCount() == 1);
    model.observe({true, 1, 102, 12, 22});
    CHECK(model.trailPointCount() == 2);
}

TEST_CASE("Navigation sequence wrap and out of order values follow observation order") {
    NavigationViewModel model;
    model.observe({true, 1, std::numeric_limits<quint32>::max(), 10, 20});
    model.observe({true, 1, 0, 11, 21});
    model.observe({true, 1, 100, 12, 22});
    model.observe({true, 1, 99, 13, 23});
    CHECK(model.trailCoordinates() ==
          QList<QGeoCoordinate>{{10, 20}, {11, 21}, {12, 22}, {13, 23}});
}

TEST_CASE("Navigation trail retains exactly the newest 1024 of 1100 distinct observations") {
    NavigationViewModel model;
    for (quint32 i = 0; i < 1100; ++i) {
        model.observe({true, 1, i, static_cast<double>(i) / 100, 20});
        CHECK(model.trailPointCount() <= NavigationViewModel::trailCapacity);
        const auto count = i + 1;
        if (count == 1023 || count == 1024 || count == 1025 || count == 1100) {
            CHECK(model.trailPointCount() == std::min<int>(count, 1024));
            CHECK(model.trailCoordinates().first() ==
                  QGeoCoordinate{(count > 1024 ? count - 1024 : 0) / 100.0, 20});
            CHECK(model.trailCoordinates().last() == QGeoCoordinate{i / 100.0, 20});
        }
    }
    REQUIRE(model.trailPointCount() == 1024);
    CHECK(model.trailCoordinates().first() == QGeoCoordinate{0.76, 20});
    CHECK(model.trailCoordinates().last() == QGeoCoordinate{10.99, 20});
    CHECK(model.originCoordinate() == QGeoCoordinate{0, 20});
    for (int i = 0; i < NavigationViewModel::trailCapacity; ++i) {
        CHECK(model.trailCoordinates()[i] == QGeoCoordinate{(i + 76) / 100.0, 20});
    }
}

TEST_CASE("Navigation aircraft identity change resets origin and trail even with equal sequence") {
    NavigationViewModel model;
    model.observe({true, 7, 10, 10, 20});
    model.observe({true, 7, 11, 11, 21});
    model.observe({true, 8, 11, 30, 40});
    CHECK(model.aircraftId() == 8);
    CHECK(model.originCoordinate() == QGeoCoordinate{30, 40});
    CHECK(model.currentCoordinate() == model.originCoordinate());
    REQUIRE(model.trailPointCount() == 1);
    CHECK(model.trailCoordinates().first() == model.originCoordinate());
}

TEST_CASE("Navigation retains canonical dateline and polar coordinates") {
    NavigationViewModel model;
    const QList<QGeoCoordinate> expected{
        {89.999, 179.999999}, {-89.999, -179.999999}, {90, -180}, {-90, -180}, {0, 0}};
    quint32 sequence = 0;
    for (const auto &coordinate : expected) {
        model.observe({true, 1, sequence++, coordinate.latitude(), coordinate.longitude()});
        CHECK(model.currentCoordinate() == coordinate);
    }
    CHECK(model.trailCoordinates() == expected);
    model.observe({true, 1, sequence, 0, 180});
    CHECK(model.currentCoordinate().longitude() == -180);
}

TEST_CASE("Navigation ignores missing data and invalid observations without corrupting state") {
    NavigationViewModel model;
    model.observe({true, 1, 1, 10, 20});
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    const auto inf = std::numeric_limits<double>::infinity();
    for (const PositionObservation value : {PositionObservation{false, 2, 2, 30, 40},
                                            {true, 0, 2, 30, 40},
                                            {true, 2, 2, nan, 40},
                                            {true, 2, 2, 30, nan},
                                            {true, 2, 2, inf, 40},
                                            {true, 2, 2, 30, -inf},
                                            {true, 2, 2, 90.1, 40},
                                            {true, 2, 2, -90.1, 40},
                                            {true, 2, 2, 30, 180.1},
                                            {true, 2, 2, 30, -180.1}}) {
        model.observe(value);
        CHECK(model.aircraftId() == 1);
        CHECK(model.currentCoordinate() == QGeoCoordinate{10, 20});
        CHECK(model.originCoordinate() == QGeoCoordinate{10, 20});
        CHECK(model.trailPointCount() == 1);
    }
    model.observe({true, 1, 2, 11, 21});
    CHECK(model.trailPointCount() == 2); // Rejected samples did not consume sequence 2.
}

TEST_CASE("Navigation notifications expose completed coherent state") {
    NavigationViewModel model;
    int positions = 0;
    int trails = 0;
    QObject::connect(&model, &NavigationViewModel::positionChanged, &model, [&] {
        ++positions;
        REQUIRE(model.hasPosition());
        REQUIRE(model.originCoordinate().isValid());
        REQUIRE(!model.trailCoordinates().isEmpty());
        CHECK(model.currentCoordinate() == model.trailCoordinates().last());
    });
    QObject::connect(&model, &NavigationViewModel::trailChanged, &model, [&] {
        ++trails;
        CHECK(model.currentCoordinate() == model.trailCoordinates().last());
    });
    model.observe({true, 1, 1, 10, 20});
    model.observe({true, 1, 2, 10, 20});
    model.observe({true, 1, 3, 11, 21});
    model.observe({true, 2, 3, 11, 21});
    CHECK(positions == 3);
    CHECK(trails == 3);
}

TEST_CASE("Navigation accepts coordinates and heading atomically including heading only updates") {
    NavigationViewModel model;
    model.observe({true, 7, 100, 10, 20, 90});
    model.observe({true, 7, 100, 11, 21, 180});
    CHECK(model.currentCoordinate() == QGeoCoordinate{10, 20});
    CHECK(model.heading() == 90);
    int positions = 0;
    int trails = 0;
    QObject::connect(&model, &NavigationViewModel::positionChanged, &model, [&] {
        ++positions;
        CHECK(model.heading() == 180);
        CHECK(model.currentCoordinate() == QGeoCoordinate{10, 20});
    });
    QObject::connect(&model, &NavigationViewModel::trailChanged, &model, [&] { ++trails; });
    model.observe({true, 7, 101, 10, 20, 180});
    CHECK(positions == 1);
    CHECK(trails == 0);
    CHECK(model.trailPointCount() == 1);
    for (const auto heading : {std::numeric_limits<double>::quiet_NaN(),
                               std::numeric_limits<double>::infinity(), -1.0, 360.0}) {
        model.observe({true, 8, 102, 30, 40, heading});
        CHECK(model.aircraftId() == 7);
        CHECK(model.heading() == 180);
        CHECK(model.originCoordinate() == QGeoCoordinate{10, 20});
    }
}
