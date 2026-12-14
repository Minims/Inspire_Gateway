import unittest

from esphome import config_validation as cv
from zigbee.components.inspire_tx import LAMP_SCHEMA, validate_lamps


class LampProfiles(unittest.TestCase):
    def test_profiles(self):
        first = dict(name="Entrée", address="0102030405", remote_id="C0D786D0", channel=7)
        second = dict(name="Salon", address="4E22C32B40", remote_id="70145359", frequency="2412 MHz")
        lamps = validate_lamps([LAMP_SCHEMA(first), LAMP_SCHEMA(second)])
        self.assertEqual([lamp["name"] for lamp in lamps], ["entree", "salon"])
        self.assertEqual(lamps[1]["frequency"], 2412000000)
        for invalid in (
            dict(first, frequency="2407 MHz"),
            {key: value for key, value in first.items() if key != "channel"},
            dict(first, channel=84),
            dict(second, name="Bureau", frequency="2407.5 MHz"),
            dict(first, address="4E22C32B"),
            dict(first, remote_id="1234567X"),
            dict(first, name="SALON"),
        ):
            with self.subTest(invalid=invalid), self.assertRaises(cv.Invalid):
                validate_lamps([LAMP_SCHEMA(invalid), LAMP_SCHEMA(second)])
