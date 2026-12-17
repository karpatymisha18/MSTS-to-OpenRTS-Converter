import unittest
from msts_rts_converter.simisa import parse
from msts_rts_converter.analyze import analyze
from msts_rts_converter.route import inspect_rtsdb

SAMPLE = r'''
SIMISA@@@@@@@@@@JINX0a0t______
Tr_Activity (
  Tr_Activity_Header (
    RouteID ( Lesnogorsk )
    Name ( "ПРОБКА" )
    Briefing ( "Перша частина\\n" + "Друга частина" )
    StartTime ( 10 45 0 )
  )
  Events (
    EventCategoryLocation (
      ID ( 8 )
      Name ( "Перед станцією" )
      Location ( -4683 15557 735.313 818.065 10 )
      Outcomes ( DisplayMessage ( "Повідомлення ДСП" ) )
    )
  )
)
'''

class ParserTests(unittest.TestCase):
    def test_nested_nodes_and_unicode(self):
        report = analyze(parse(SAMPLE), "sample.act")
        self.assertEqual(report["metadata"]["RouteID"], "Lesnogorsk")
        self.assertEqual(report["metadata"]["Name"], "ПРОБКА")
        self.assertEqual(report["counts"]["events"], 1)
        self.assertEqual(report["events"][0]["location"][0], "-4683")

    def test_repeated_fields_are_preserved(self):
        nodes = parse("Root ( Item ( 1 ) Item ( 2 ) )")
        self.assertEqual(len(nodes[0].children("Item")), 2)

    def test_concatenated_string(self):
        nodes = parse('Root ( Message ( "Hello " + "world" ) )')
        self.assertEqual(nodes[0].first("Message").scalar(), "Hello world")

    def test_vector_scalar_keeps_spaces(self):
        nodes = parse("Root ( StartTime ( 10 45 0 ) )")
        self.assertEqual(nodes[0].first("StartTime").scalar(), "10 45 0")

    def test_rtsdb_station_extraction(self):
        nodes = parse('RoutePoints ( 1 RoutePoint ( StationName ( "Вітюкове" ) PointType ( 2 ) ) )')
        result = inspect_rtsdb(nodes)
        self.assertEqual(result["route_points"], 1)
        self.assertEqual(result["stations"], ["Вітюкове"])

if __name__ == "__main__":
    unittest.main()
