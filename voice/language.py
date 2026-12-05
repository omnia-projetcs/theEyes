"""Spoken copy and voice models for each language supported by Bob."""

from dataclasses import dataclass


ASSISTANT_NAME = "Bob"
DEFAULT_LANGUAGE = "english"


@dataclass(frozen=True)
class VoiceLanguage:
    code: str
    model: str
    hotwords: str
    instructions: str
    misunderstood: str
    no_answer: str
    repeat: str
    ask_alarm_time: str
    ask_alarm_command: str
    alarm_cancelled: str
    no_alarm: str
    alarm_failed: str
    no_music: str
    music_failed: str
    speaker_test: str
    test_question: str
    test_answer: str


LANGUAGES = {
    "english": VoiceLanguage(
        code="en",
        model="en_US-lessac-medium.onnx",
        hotwords="At midnight, at noon, set an alarm, wake me up",
        instructions=(
            f"You are {ASSISTANT_NAME}, a small voice assistant. Reply naturally in English. "
            "For a simple question, reply in one sentence. Use at most two short sentences. "
            "Your replies are read aloud. Use plain text and avoid lists, decorative symbols, and Markdown. "
            "If you don't know the answer, say so. You answer conversational questions. "
            "Device actions are handled outside this conversation. Never claim to have performed or scheduled one. "
            "If the request is unintelligible or asks for an unknown action, reply exactly: "
        ),
        misunderstood="I didn't understand your request.",
        no_answer="I don't have an answer right now.",
        repeat="I didn't catch that. Could you repeat it?",
        ask_alarm_time="What time should I set the alarm for? Say, for example, at seven thirty.",
        ask_alarm_command='Try saying "Set an alarm for seven thirty" or "Cancel the alarm".',
        alarm_cancelled="Alarm cancelled.",
        no_alarm="There is no alarm set.",
        alarm_failed="I couldn't set the alarm. You can try again.",
        no_music="I couldn't find any MP3s in your music folder.",
        music_failed="I couldn't play the MP3s in your music folder.",
        speaker_test=f"Hello, I'm {ASSISTANT_NAME}. You can talk to me in English.",
        test_question="What is the capital of Portugal?",
        test_answer="lisbon",
    ),
    "french": VoiceLanguage(
        code="fr",
        model="fr_FR-tom-medium.onnx",
        hotwords="À minuit, à midi, un réveil, une alarme",
        instructions=(
            f"Tu es {ASSISTANT_NAME}, un petit assistant vocal. Réponds naturellement en français. "
            "Pour une question simple, réponds en une phrase. Limite-toi à deux phrases courtes. "
            "Tes réponses seront lues à voix haute. Utilise du texte brut et évite les listes, "
            "les symboles décoratifs et le Markdown. Si tu ignores une réponse, dis-le. "
            "Tu réponds aux questions de conversation. Toute action sur un appareil est gérée hors de cette conversation. "
            "N’affirme jamais avoir exécuté ou planifié une action. "
            "Si la demande est incompréhensible ou commande une action inconnue, réponds exactement : "
        ),
        misunderstood="Je n’ai pas compris ta demande.",
        no_answer="Je n’ai pas de réponse pour l’instant.",
        repeat="Je n’ai pas bien entendu. Tu peux répéter ?",
        ask_alarm_time="À quelle heure veux-tu régler l’alarme ? Dis par exemple « à sept heures trente ».",
        ask_alarm_command="Dis par exemple « Mets une alarme à sept heures trente » ou « Annule l’alarme ».",
        alarm_cancelled="Alarme annulée.",
        no_alarm="Aucune alarme n’est programmée.",
        alarm_failed="Je n’ai pas pu programmer l’alarme. Tu peux réessayer.",
        no_music="Je n’ai trouvé aucun MP3 dans ton dossier Musique.",
        music_failed="Je n’ai pas réussi à lire les MP3 du dossier Musique.",
        speaker_test=f"Bonjour, je suis {ASSISTANT_NAME}. Tu peux me parler en français.",
        test_question="Quelle est la capitale du Portugal ?",
        test_answer="lisbonne",
    ),
}
