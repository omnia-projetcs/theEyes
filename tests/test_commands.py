import unittest
from datetime import datetime, timedelta

from theeyes_voice import PARIS, alarm_request, alarm_time, alarm_words, wants_music


class VoiceCommands(unittest.TestCase):
    now = datetime(2026, 12, 12, 16, 30, 45, tzinfo=PARIS)

    def test_music(self):
        for command in ("Mets de la musique", "Bob, joue un morceau", "écouter de la musique"):
            self.assertTrue(wants_music(command), command)
        for example in ("Je ne veux pas écouter de musique", "Ne mets pas de musique",
                        "Pourquoi écouter de la musique ?", "Comment jouer un morceau ?"):
            self.assertFalse(wants_music(example), example)
        self.assertTrue(wants_music("Play some music", "en"))
        self.assertFalse(wants_music("Don't play music", "en"))

    def test_alarms(self):
        for language, command, hour, minute in (
            ("fr", "Mets une alarme à sept heures trente", 7, 30),
            ("fr", "Réveille-moi demain à huit heures moins le quart", 7, 45),
            ("fr", "Réveille-moi à minuit moins dix", 23, 50),
            ("fr", "Réveille-moi à 8 heures et quart", 8, 15),
            ("en", "Set an alarm for seven thirty", 7, 30),
            ("en", "Wake me up tomorrow at quarter to eight", 7, 45),
        ):
            action, words = alarm_request(alarm_words(command, language), language)
            self.assertEqual(action, "set")
            when = alarm_time(words, self.now, language)
            self.assertIsNotNone(when, command)
            self.assertEqual((when.hour, when.minute), (hour, minute))

    def test_read_and_cancel(self):
        for language, command in (("fr", "Mon réveil est réglé à quelle heure ?"),
                                  ("fr", "Quelle est la prochaine alarme ?"),
                                  ("en", "What time is my alarm set for?")):
            self.assertEqual(alarm_request(alarm_words(command, language), language)[0], "status")
        self.assertEqual(alarm_request(alarm_words("Annule l'alarme"))[0], "cancel")

    def test_relative_time(self):
        for lang, command in (("fr", "Réveille-moi dans 20 minutes"),
                              ("en", "Wake me up in twenty minutes")):
            action, words = alarm_request(alarm_words(command, lang), lang)
            self.assertEqual(action, "set")
            self.assertEqual(alarm_time(words, self.now, lang), self.now + timedelta(minutes=20))
        self.assertIsNone(alarm_time("dans 0 minute", self.now))
        self.assertIsNone(alarm_time("dans 72 heures", self.now))
        change = datetime(2027, 3, 28, 1, 50, tzinfo=PARIS)
        self.assertEqual(alarm_time("dans vingt minutes", change).hour, 3)
        self.assertIsNone(alarm_time("aujourd hui a 2 h 30", change))
