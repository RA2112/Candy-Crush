#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace std;

#ifndef CANDY_CRUSH_PROJECT_DIR
#define CANDY_CRUSH_PROJECT_DIR "."
#endif

const int WINDOW_WIDTH = 600;
const int WINDOW_HEIGHT = 680;
const int BOARD_SIZE = 8;
const int CELL_SIZE = 70;
const int BOARD_X = 20;
const int BOARD_Y = 100;
const int CANDY_TYPES = 6;
const float HUD_X = 20.f;
const float HUD_Y = 29.f;
const float HUD_WIDTH = 560.f;
const float HUD_HEIGHT = 58.f;
const float PAUSE_BUTTON_X = 170.f;
const float PAUSE_FIRST_BUTTON_Y = 220.f;
const float PAUSE_BUTTON_GAP = 70.f;

int board[BOARD_SIZE][BOARD_SIZE] = {};
int movesLeft = 0;
int targetScore = 0;
int score = 0;
string levelError;
int selectedRow = -1;
int selectedColumn = -1;
int hoveredRow = -1;
int hoveredColumn = -1;
sf::Font gameFont;
bool fontLoaded = false;
sf::Texture candyTextures[7];
bool candyTexturesLoaded = false;
string candyTextureError;
// Text remains in the logical view, while glyphs are generated at the
// physical fullscreen scale for sharper rendering.
float textRenderScale = 1.f;
sf::SoundBuffer invalidSwapBuffer1;
sf::SoundBuffer invalidSwapBuffer2;
optional<sf::Sound> invalidSwapSound;

struct AudioClip
{
    sf::SoundBuffer buffer;
    optional<sf::Sound> sound;
    bool available = false;
    float volume = 50.f;
};

enum class AudioEvent
{
    MATCH_RIZZ,
    COMBO_SHEESH,
    VICTORY_LETS_GO,
    RECORD_GIGACHAD,
    GAME_OVER_FINE
};

AudioClip matchRizzAudio;
AudioClip comboSheeshAudio;
AudioClip victoryLetsGoAudio;
AudioClip recordGigachadAudio;
AudioClip gameOverFineAudio;
vector<AudioEvent> queuedAudioEvents;
bool audioLoaded = false;
bool audioMuted = false;
int nextInvalidVoiceIndex = 0;
vector<int> queuedInvalidVoiceIndices;
bool invalidSwapVoiceAvailable[2] = {false, false};
bool resultAudioPlayed = false;
bool isNewAllTimeRecord = false;
mt19937 randomGenerator(random_device{}());
bool fullscreen = false;
sf::Vector2u windowedSize({WINDOW_WIDTH, WINDOW_HEIGHT});

enum class GameState
{
    MENU,
    NAME_ENTRY,
    PLAYING,
    PAUSED,
    WIN,
    GAME_OVER,
    ERROR,
    LEADERBOARD
};

enum class AnimationPhase
{
    NONE,
    SWAP,
    POP,
    FALL
};

AnimationPhase animationPhase = AnimationPhase::NONE;
bool animationActive = false;
bool animationInvalidSwap = false;
float animationTime = 0.f;
float animationDuration = 0.f;
int animationStart[BOARD_SIZE][BOARD_SIZE] = {};
int animationSwapped[BOARD_SIZE][BOARD_SIZE] = {};
int animationRow1 = 0;
int animationColumn1 = 0;
int animationRow2 = 0;
int animationColumn2 = 0;
vector<sf::Vector2f> clearedPositions;
vector<int> clearedCandyValues;
sf::Vector2f scorePopupPosition;
int animationScore = 0;
int lastCascadeCount = 0;
int animationCascadeCount = 0;
GameState pendingResult = GameState::PLAYING;
bool hasPendingResult = false;

struct CandyParticle
{
    sf::Vector2f position;
    sf::Vector2f velocity;
    float life = 0.f;
    float maxLife = 0.45f;
    float size = 2.f;
    sf::Color color = sf::Color::White;
};

vector<CandyParticle> candyParticles;

int resolveMatches();
void drawText(sf::RenderWindow& window, const string& message,
              float x, float y, unsigned int size, sf::Color color);

void applyLetterboxView(sf::RenderWindow& window)
{
    sf::Vector2u windowSize = window.getSize();
    if (windowSize.x == 0 || windowSize.y == 0)
        return;

    float logicalRatio = static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT;
    float windowRatio = static_cast<float>(windowSize.x) / windowSize.y;
    float viewportWidth = 1.f;
    float viewportHeight = 1.f;
    float viewportLeft = 0.f;
    float viewportTop = 0.f;

    if (windowRatio > logicalRatio)
    {
        viewportWidth = logicalRatio / windowRatio;
        viewportLeft = (1.f - viewportWidth) / 2.f;
    }
    else
    {
        viewportHeight = windowRatio / logicalRatio;
        viewportTop = (1.f - viewportHeight) / 2.f;
    }

    sf::View logicalView;
    logicalView.setCenter({WINDOW_WIDTH / 2.f, WINDOW_HEIGHT / 2.f});
    logicalView.setSize({static_cast<float>(WINDOW_WIDTH),
                         static_cast<float>(WINDOW_HEIGHT)});
    logicalView.setViewport(sf::FloatRect({viewportLeft, viewportTop},
                                          {viewportWidth, viewportHeight}));
    window.setView(logicalView);

    float physicalWidth = windowSize.x * viewportWidth;
    float physicalHeight = windowSize.y * viewportHeight;
    textRenderScale = max(1.f, min(physicalWidth / WINDOW_WIDTH,
                                   physicalHeight / WINDOW_HEIGHT));
}

void toggleFullscreen(sf::RenderWindow& window)
{
    if (!fullscreen)
    {
        windowedSize = window.getSize();
        sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
        window.create(sf::VideoMode({desktop.size.x, desktop.size.y}),
                      "Candy Crush", sf::State::Fullscreen);
        fullscreen = true;
    }
    else
    {
        window.create(sf::VideoMode({windowedSize.x, windowedSize.y}),
                      "Candy Crush", sf::State::Windowed);
        fullscreen = false;
    }

    window.setFramerateLimit(60);
    applyLetterboxView(window);
}

GameState gameState = GameState::MENU;
const string DATA_DIRECTORY = CANDY_CRUSH_PROJECT_DIR;
const string SAVE_FILE = DATA_DIRECTORY + "/savegame.txt";
const string TEMP_SAVE_FILE = DATA_DIRECTORY + "/savegame.tmp";
const string LEADERBOARD_FILE = DATA_DIRECTORY + "/leaderboard.txt";
int menuSelection = 0;
int pauseSelection = 0;
int resultSelection = 0;
string menuMessage;
string playerName;
string nameInput;
string nameEntryMessage;
string gameplayMessage;
float gameplayMessageTime = 0.f;
float visualTime = 0.f;
int elapsedSeconds = 0;
float elapsedTimer = 0.f;

struct LeaderboardEntry
{
    string username;
    int score = 0;
    int timeSeconds = 0;
};

vector<LeaderboardEntry> leaderboardEntries;
string leaderboardMessage;

bool leaderboardEntryWasRecorded = false;

string formatTime(int seconds)
{
    int minutes = seconds / 60;
    int remainingSeconds = seconds % 60;
    string result = to_string(minutes) + ":";
    if (remainingSeconds < 10)
        result += "0";
    result += to_string(remainingSeconds);
    return result;
}

bool loadAudioClip(AudioClip& clip, const string& filename, float volume)
{
    clip.volume = volume;
    clip.available = clip.buffer.loadFromFile(filename);
    if (!clip.available)
        return false;

    clip.sound.emplace(clip.buffer);
    clip.sound->setVolume(clip.volume);
    return true;
}

void loadAudio()
{
    invalidSwapVoiceAvailable[0] = invalidSwapBuffer1.loadFromFile(
        "assets/audio/invalid_swap_1.wav");
    invalidSwapVoiceAvailable[1] = invalidSwapBuffer2.loadFromFile(
        "assets/audio/invalid_swap_2.wav");

    if (invalidSwapVoiceAvailable[0])
        invalidSwapSound.emplace(invalidSwapBuffer1);
    else if (invalidSwapVoiceAvailable[1])
        invalidSwapSound.emplace(invalidSwapBuffer2);

    if (invalidSwapSound)
        invalidSwapSound->setVolume(48.f);

    // These are long-lived buffers. Their matching Sound objects keep a
    // reference to them for the entire lifetime of the game.
    loadAudioClip(matchRizzAudio, "assets/audio/match_rizz.mp3", 34.f);
    loadAudioClip(comboSheeshAudio, "assets/audio/combo_sheesh.mp3", 38.f);
    loadAudioClip(victoryLetsGoAudio, "assets/audio/victory_lets_go.mp3", 32.f);
    loadAudioClip(recordGigachadAudio, "assets/audio/record_gigachad.mp3", 30.f);
    loadAudioClip(gameOverFineAudio, "assets/audio/game_over_fine.mp3", 34.f);

    audioLoaded = invalidSwapVoiceAvailable[0] ||
                  invalidSwapVoiceAvailable[1] ||
                  matchRizzAudio.available || comboSheeshAudio.available ||
                  victoryLetsGoAudio.available || recordGigachadAudio.available ||
                  gameOverFineAudio.available;
}

bool loadCandyTextures()
{
    const string texturePaths[7] = {
        "",
        "assets/candies/red.png",
        "assets/candies/orange.png",
        "assets/candies/yellow.png",
        "assets/candies/green.png",
        "assets/candies/blue.png",
        "assets/candies/purple.png"
    };

    for (int candy = 1; candy <= CANDY_TYPES; candy++)
    {
        if (!candyTextures[candy].loadFromFile(texturePaths[candy]))
        {
            candyTextureError = "Could not load candy sprite: " +
                                texturePaths[candy];
            return false;
        }

        // Smooth filtering keeps the original 256x256 artwork clean when it
        // is fitted into a 70x70 board cell.
        candyTextures[candy].setSmooth(true);
    }

    candyTexturesLoaded = true;
    return true;
}

int followingInvalidVoiceIndex(int currentIndex)
{
    return (currentIndex + 1) % 2;
}

bool verifyInvalidVoiceSequence()
{
    const int expected[8] = {0, 1, 0, 1, 0, 1, 0, 1};
    int testIndex = 0;

    for (int attempt = 0; attempt < 8; attempt++)
    {
        if (testIndex != expected[attempt])
            return false;
        testIndex = followingInvalidVoiceIndex(testIndex);
    }
    return true;
}

void playInvalidVoiceIndex(int voiceIndex)
{
    if (!audioLoaded || audioMuted || !invalidSwapSound)
        return;

    const sf::SoundBuffer& selectedBuffer = voiceIndex == 0
        ? invalidSwapBuffer1 : invalidSwapBuffer2;
    if (!invalidSwapVoiceAvailable[voiceIndex])
        return;

    invalidSwapSound->setBuffer(selectedBuffer);
    invalidSwapSound->play();
}

AudioClip* audioClipForEvent(AudioEvent event)
{
    switch (event)
    {
        case AudioEvent::MATCH_RIZZ: return &matchRizzAudio;
        case AudioEvent::COMBO_SHEESH: return &comboSheeshAudio;
        case AudioEvent::VICTORY_LETS_GO: return &victoryLetsGoAudio;
        case AudioEvent::RECORD_GIGACHAD: return &recordGigachadAudio;
        case AudioEvent::GAME_OVER_FINE: return &gameOverFineAudio;
    }
    return nullptr;
}

bool newAudioIsPlaying()
{
    const AudioClip* clips[] = {
        &matchRizzAudio, &comboSheeshAudio, &victoryLetsGoAudio,
        &recordGigachadAudio, &gameOverFineAudio
    };

    for (const AudioClip* clip : clips)
    {
        if (clip->sound &&
            clip->sound->getStatus() != sf::SoundSource::Status::Stopped)
            return true;
    }
    return false;
}

void stopNewAudio()
{
    AudioClip* clips[] = {
        &matchRizzAudio, &comboSheeshAudio, &victoryLetsGoAudio,
        &recordGigachadAudio, &gameOverFineAudio
    };

    for (AudioClip* clip : clips)
    {
        if (clip->sound)
            clip->sound->stop();
    }
}

bool isCelebrationAudioEvent(AudioEvent event)
{
    return event == AudioEvent::VICTORY_LETS_GO ||
           event == AudioEvent::RECORD_GIGACHAD;
}

void stopCelebrationAudio()
{
    // Returning to the menu cancels only the two terminal celebration clips.
    // Other effects, including the invalid-swap voice queue, are preserved.
    if (victoryLetsGoAudio.sound)
        victoryLetsGoAudio.sound->stop();
    if (recordGigachadAudio.sound)
        recordGigachadAudio.sound->stop();

    queuedAudioEvents.erase(
        remove_if(queuedAudioEvents.begin(), queuedAudioEvents.end(),
                  [](AudioEvent event)
                  {
                      return isCelebrationAudioEvent(event);
                  }),
        queuedAudioEvents.end());
}

void playAudioEvent(AudioEvent event)
{
    AudioClip* clip = audioClipForEvent(event);
    if (!clip || !clip->available || !clip->sound)
        return;

    clip->sound->play();
}

bool isTerminalAudioEvent(AudioEvent event)
{
    return event == AudioEvent::VICTORY_LETS_GO ||
           event == AudioEvent::RECORD_GIGACHAD ||
           event == AudioEvent::GAME_OVER_FINE;
}

void queueAudioEvent(AudioEvent event)
{
    if (audioMuted ||
        (gameState == GameState::MENU && isCelebrationAudioEvent(event)))
        return;

    AudioClip* clip = audioClipForEvent(event);
    if (!clip || !clip->available)
        return;

    if (isTerminalAudioEvent(event))
    {
        // Terminal results outrank pending match sounds. The current sound
        // is stopped only for this priority handoff; invalid voices are not.
        queuedAudioEvents.clear();
        stopNewAudio();
    }

    queuedAudioEvents.push_back(event);
}

void updateAudio()
{
    if (!audioLoaded || audioMuted)
        return;

    // Menu transitions can happen between input processing and this update.
    // Do not consume or restart terminal celebration events while on the menu.
    if (gameState == GameState::MENU)
    {
        queuedAudioEvents.erase(
            remove_if(queuedAudioEvents.begin(), queuedAudioEvents.end(),
                      [](AudioEvent event)
                      {
                          return isCelebrationAudioEvent(event);
                      }),
            queuedAudioEvents.end());
        return;
    }

    bool invalidVoicePlaying = invalidSwapSound &&
        invalidSwapSound->getStatus() != sf::SoundSource::Status::Stopped;

    if (!queuedInvalidVoiceIndices.empty())
    {
        if (invalidVoicePlaying)
            return;

        int nextVoice = queuedInvalidVoiceIndices.front();
        queuedInvalidVoiceIndices.erase(queuedInvalidVoiceIndices.begin());
        playInvalidVoiceIndex(nextVoice);
        return;
    }

    if (invalidVoicePlaying || newAudioIsPlaying() ||
        queuedAudioEvents.empty())
        return;

    AudioEvent nextEvent = queuedAudioEvents.front();
    queuedAudioEvents.erase(queuedAudioEvents.begin());
    playAudioEvent(nextEvent);
}

void queueInvalidVoice()
{
    // Muting must not advance the deterministic Trump/Dylan index.
    if (audioMuted)
        return;

    int voiceToPlay = nextInvalidVoiceIndex;
    nextInvalidVoiceIndex = followingInvalidVoiceIndex(nextInvalidVoiceIndex);

    if (!audioLoaded || audioMuted || !invalidSwapSound)
        return;

    if (invalidSwapSound->getStatus() == sf::SoundSource::Status::Playing ||
        invalidSwapSound->getStatus() == sf::SoundSource::Status::Paused ||
        newAudioIsPlaying())
    {
        queuedInvalidVoiceIndices.push_back(voiceToPlay);
    }
    else
    {
        playInvalidVoiceIndex(voiceToPlay);
    }
}

void setAudioMuted(bool muted)
{
    audioMuted = muted;
    if (audioMuted)
    {
        if (invalidSwapSound)
            invalidSwapSound->stop();
        stopNewAudio();
        queuedInvalidVoiceIndices.clear();
        queuedAudioEvents.clear();
    }
}

void showInvalidSwapMessage()
{
    if (randomGenerator() % 2 == 0)
        gameplayMessage = "Nope! Try swapping neighboring candies.";
    else
        gameplayMessage = "That swap was a candy no-go!";
    gameplayMessageTime = 1.8f;
    queueInvalidVoice();
}

bool readBoardValues(ifstream& file, int loadedBoard[BOARD_SIZE][BOARD_SIZE])
{
    for (int row = 0; row < BOARD_SIZE; row++)
    {
        for (int column = 0; column < BOARD_SIZE; column++)
        {
            if (!(file >> loadedBoard[row][column]) ||
                loadedBoard[row][column] < 0 ||
                loadedBoard[row][column] > CANDY_TYPES)
            {
                return false;
            }
        }
    }

    return true;
}

bool saveGame()
{
    // Write a complete temporary file first.  The old valid save remains in
    // place if the program is interrupted during the write.
    ofstream saveFile(TEMP_SAVE_FILE);

    if (!saveFile)
        return false;

    saveFile << BOARD_SIZE << ' ' << BOARD_SIZE << '\n';
    saveFile << score << ' ' << movesLeft << ' ' << targetScore << ' '
             << elapsedSeconds << ' ' << nextInvalidVoiceIndex << '\n';
    saveFile << quoted(playerName) << '\n';

    for (int row = 0; row < BOARD_SIZE; row++)
    {
        for (int column = 0; column < BOARD_SIZE; column++)
            saveFile << board[row][column] << ' ';
        saveFile << '\n';
    }

    if (!saveFile)
    {
        saveFile.close();
        remove(TEMP_SAVE_FILE.c_str());
        return false;
    }

    saveFile.close();
    if (rename(TEMP_SAVE_FILE.c_str(), SAVE_FILE.c_str()) != 0)
    {
        remove(TEMP_SAVE_FILE.c_str());
        return false;
    }

    return true;
}

bool loadSaveGame()
{
    ifstream saveFile(SAVE_FILE);

    if (!saveFile)
        return false;

    int fileRows = 0;
    int fileColumns = 0;
    int loadedScore = 0;
    int loadedMoves = 0;
    int loadedTarget = 0;
    int loadedElapsedSeconds = 0;
    int loadedNextInvalidVoiceIndex = 0;
    string loadedPlayerName;
    int loadedBoard[BOARD_SIZE][BOARD_SIZE] = {};

    if (!(saveFile >> fileRows >> fileColumns) ||
        fileRows != BOARD_SIZE || fileColumns != BOARD_SIZE ||
        !(saveFile >> loadedScore >> loadedMoves >> loadedTarget >>
          loadedElapsedSeconds >> loadedNextInvalidVoiceIndex) ||
        loadedScore < 0 || loadedMoves <= 0 || loadedTarget < 0 ||
        loadedElapsedSeconds < 0 ||
        loadedNextInvalidVoiceIndex < 0 || loadedNextInvalidVoiceIndex > 1 ||
        loadedScore >= loadedTarget ||
        !(saveFile >> quoted(loadedPlayerName)) ||
        loadedPlayerName.empty() || loadedPlayerName.size() > 12 ||
        !readBoardValues(saveFile, loadedBoard))
    {
        return false;
    }

    saveFile >> ws;
    if (!saveFile.eof())
        return false;

    score = loadedScore;
    movesLeft = loadedMoves;
    targetScore = loadedTarget;
    elapsedSeconds = loadedElapsedSeconds;
    elapsedTimer = 0.f;
    nextInvalidVoiceIndex = loadedNextInvalidVoiceIndex;
    queuedInvalidVoiceIndices.clear();
    playerName = loadedPlayerName;

    for (int row = 0; row < BOARD_SIZE; row++)
        for (int column = 0; column < BOARD_SIZE; column++)
            board[row][column] = loadedBoard[row][column];

    selectedRow = -1;
    selectedColumn = -1;
    return true;
}

bool saveExistsAndIsValid()
{
    ifstream saveFile(SAVE_FILE);

    if (!saveFile)
        return false;

    int fileRows = 0;
    int fileColumns = 0;
    int savedScore = 0;
    int savedMoves = 0;
    int savedTarget = 0;
    int savedElapsedSeconds = 0;
    int savedNextInvalidVoiceIndex = 0;
    string savedPlayerName;
    int savedBoard[BOARD_SIZE][BOARD_SIZE] = {};

    if (!(saveFile >> fileRows >> fileColumns) ||
        fileRows != BOARD_SIZE || fileColumns != BOARD_SIZE ||
        !(saveFile >> savedScore >> savedMoves >> savedTarget >>
          savedElapsedSeconds >> savedNextInvalidVoiceIndex) ||
        savedScore < 0 || savedMoves <= 0 || savedTarget < 0 ||
        savedElapsedSeconds < 0 ||
        savedNextInvalidVoiceIndex < 0 || savedNextInvalidVoiceIndex > 1 ||
        savedScore >= savedTarget ||
        !(saveFile >> quoted(savedPlayerName)) ||
        savedPlayerName.empty() || savedPlayerName.size() > 12 ||
        !readBoardValues(saveFile, savedBoard))
    {
        return false;
    }

    saveFile >> ws;
    return saveFile.eof();
}

void deleteSave()
{
    remove(SAVE_FILE.c_str());
}

bool leaderboardEntryComesFirst(const LeaderboardEntry& first,
                                const LeaderboardEntry& second)
{
    if (first.score != second.score)
        return first.score > second.score;
    return first.timeSeconds < second.timeSeconds;
}

void sortAndLimitLeaderboard(vector<LeaderboardEntry>& entries)
{
    // stable_sort preserves file/insertion order when score and time match.
    stable_sort(entries.begin(), entries.end(), leaderboardEntryComesFirst);
    if (entries.size() > 10)
        entries.resize(10);
}

bool loadLeaderboard(vector<LeaderboardEntry>& entries)
{
    entries.clear();
    ifstream leaderboardFile(LEADERBOARD_FILE);

    if (!leaderboardFile)
        return true;

    string username;
    int savedScore = 0;
    int savedTime = 0;
    while (leaderboardFile >> quoted(username) >> savedScore >> savedTime)
    {
        if (username.empty() || username.size() > 12 ||
            savedScore < 0 || savedTime < 0)
        {
            entries.clear();
            return false;
        }

        entries.push_back({username, savedScore, savedTime});
    }

    if (!leaderboardFile.eof())
    {
        entries.clear();
        return false;
    }

    sortAndLimitLeaderboard(entries);
    return true;
}

bool saveLeaderboard(const vector<LeaderboardEntry>& entries)
{
    ofstream leaderboardFile(LEADERBOARD_FILE);
    if (!leaderboardFile)
        return false;

    vector<LeaderboardEntry> sortedEntries = entries;
    sortAndLimitLeaderboard(sortedEntries);

    for (const LeaderboardEntry& entry : sortedEntries)
        leaderboardFile << quoted(entry.username) << ' '
                       << entry.score << ' ' << entry.timeSeconds << '\n';
    return static_cast<bool>(leaderboardFile);
}

bool scoreWouldSetNewRecord(const vector<LeaderboardEntry>& existingEntries,
                            int completedScore)
{
    if (existingEntries.empty())
        return completedScore > 0;

    int highestScore = existingEntries.front().score;
    for (const LeaderboardEntry& entry : existingEntries)
        highestScore = max(highestScore, entry.score);
    return completedScore > highestScore;
}

bool currentScoreWouldSetNewRecord()
{
    vector<LeaderboardEntry> existingEntries;
    if (!loadLeaderboard(existingEntries))
    {
        leaderboardMessage = "Leaderboard file is invalid; record status unavailable.";
        return false;
    }
    return scoreWouldSetNewRecord(existingEntries, score);
}

bool verifyRecordComparison()
{
    const vector<LeaderboardEntry> emptyLeaderboard;
    const vector<LeaderboardEntry> record500 = {{"old", 500, 60}};
    const vector<LeaderboardEntry> record600 = {{"old", 600, 60}};

    return scoreWouldSetNewRecord(emptyLeaderboard, 500) &&
           !scoreWouldSetNewRecord(record500, 500) &&
           scoreWouldSetNewRecord(record500, 600) &&
           !scoreWouldSetNewRecord(record600, 500);
}

bool verifyLeaderboardOrdering()
{
    vector<LeaderboardEntry> scorePriority = {
        {"Player A", 800, 56},
        {"Player B", 850, 92},
        {"Player C", 810, 111}
    };
    sortAndLimitLeaderboard(scorePriority);
    if (scorePriority[0].username != "Player B" ||
        scorePriority[1].username != "Player C" ||
        scorePriority[2].username != "Player A")
        return false;

    vector<LeaderboardEntry> equalScores = {
        {"Player A", 850, 100},
        {"Player B", 850, 80},
        {"Player C", 850, 90}
    };
    sortAndLimitLeaderboard(equalScores);
    if (equalScores[0].username != "Player B" ||
        equalScores[1].username != "Player C" ||
        equalScores[2].username != "Player A")
        return false;

    vector<LeaderboardEntry> identicalEntries = {
        {"First Player", 700, 30},
        {"Second Player", 700, 30}
    };
    sortAndLimitLeaderboard(identicalEntries);
    if (identicalEntries[0].username != "First Player" ||
        identicalEntries[1].username != "Second Player")
        return false;

    vector<LeaderboardEntry> manyEntries;
    for (int index = 0; index < 12; index++)
        manyEntries.push_back({"Player " + to_string(index), index, index});
    sortAndLimitLeaderboard(manyEntries);
    return manyEntries.size() == 10 && manyEntries.front().score == 11 &&
           manyEntries.back().score == 2;
}

void recordWinOnLeaderboard()
{
    if (leaderboardEntryWasRecorded)
        return;

    vector<LeaderboardEntry> entries;
    if (!loadLeaderboard(entries))
    {
        isNewAllTimeRecord = false;
        leaderboardMessage = "Leaderboard file is invalid; result was not saved.";
        leaderboardEntryWasRecorded = true;
        return;
    }

    // Compare against this exact pre-insertion state. Do not reload after the
    // current result has been added.
    isNewAllTimeRecord = scoreWouldSetNewRecord(entries, score);

    entries.push_back({playerName, score, elapsedSeconds});
    sortAndLimitLeaderboard(entries);

    if (saveLeaderboard(entries))
        leaderboardMessage = "Your result was added to the leaderboard.";
    else
        leaderboardMessage = "The result could not be saved.";

    leaderboardEntryWasRecorded = true;
}

bool loadLevel(const string& filename)
{
    ifstream levelFile(filename);

    if (!levelFile)
    {
        levelError = "Could not open level.txt";
        return false;
    }

    int fileRows = 0;
    int fileColumns = 0;

    if (!(levelFile >> fileRows >> fileColumns) ||
        fileRows != BOARD_SIZE || fileColumns != BOARD_SIZE)
    {
        levelError = "Level dimensions must be 8 by 8";
        return false;
    }

    if (!(levelFile >> movesLeft >> targetScore) ||
        movesLeft < 0 || targetScore < 0)
    {
        levelError = "Moves and target must be non-negative";
        return false;
    }

    for (int row = 0; row < BOARD_SIZE; row++)
    {
        for (int column = 0; column < BOARD_SIZE; column++)
        {
            if (!(levelFile >> board[row][column]))
            {
                levelError = "Level does not contain 8 complete rows";
                return false;
            }

            if (board[row][column] < 0 || board[row][column] > CANDY_TYPES)
            {
                levelError = "Candy values must be between 0 and 6";
                return false;
            }
        }
    }

    return true;
}

void startNewGame()
{
    if (loadLevel("level.txt"))
    {
        stopNewAudio();
        score = 0;
        elapsedSeconds = 0;
        elapsedTimer = 0.f;
        playerName.clear();
        nameInput.clear();
        nameEntryMessage.clear();
        gameplayMessage.clear();
        gameplayMessageTime = 0.f;
        candyParticles.clear();
        nextInvalidVoiceIndex = 0;
        queuedInvalidVoiceIndices.clear();
        queuedAudioEvents.clear();
        resultAudioPlayed = false;
        isNewAllTimeRecord = false;
        leaderboardEntryWasRecorded = false;
        selectedRow = -1;
        selectedColumn = -1;
        gameState = GameState::NAME_ENTRY;
        menuMessage.clear();
        deleteSave();
    }
    else
    {
        gameState = GameState::ERROR;
    }
}

void continueGame()
{
    if (loadSaveGame())
    {
        stopNewAudio();
        gameplayMessage.clear();
        gameplayMessageTime = 0.f;
        candyParticles.clear();
        queuedAudioEvents.clear();
        resultAudioPlayed = false;
        isNewAllTimeRecord = false;
        leaderboardEntryWasRecorded = false;
        gameState = GameState::PLAYING;
        menuMessage.clear();
    }
    else
    {
        menuMessage = "No valid saved game is available.";
    }
}

void restartGame()
{
    startNewGame();
}

void beginNamedGame()
{
    if (nameInput.empty())
    {
        nameEntryMessage = "Please enter a username first.";
        return;
    }

    playerName = nameInput;
    elapsedSeconds = 0;
    elapsedTimer = 0.f;
    gameState = GameState::PLAYING;
    nameEntryMessage.clear();
}

bool areAdjacent(int row1, int column1, int row2, int column2)
{
    int rowDifference = row1 - row2;
    int columnDifference = column1 - column2;

    return (rowDifference == 0 && abs(columnDifference) == 1) ||
           (columnDifference == 0 && abs(rowDifference) == 1);
}

int randomCandy()
{
    uniform_int_distribution<int> distribution(1, CANDY_TYPES);
    return distribution(randomGenerator);
}

void swapCandies(int row1, int column1, int row2, int column2)
{
    int temporary = board[row1][column1];
    board[row1][column1] = board[row2][column2];
    board[row2][column2] = temporary;
}

bool findMatches(bool matched[BOARD_SIZE][BOARD_SIZE])
{
    for (int row = 0; row < BOARD_SIZE; row++)
        for (int column = 0; column < BOARD_SIZE; column++)
            matched[row][column] = false;

    bool foundMatch = false;

    for (int row = 0; row < BOARD_SIZE; row++)
    {
        int column = 0;
        while (column < BOARD_SIZE)
        {
            int candy = board[row][column];
            int runStart = column;

            while (column < BOARD_SIZE && board[row][column] == candy)
                column++;

            int runLength = column - runStart;
            if (candy != 0 && runLength >= 3)
            {
                foundMatch = true;
                for (int matchColumn = runStart; matchColumn < column; matchColumn++)
                    matched[row][matchColumn] = true;
            }
        }
    }

    for (int column = 0; column < BOARD_SIZE; column++)
    {
        int row = 0;
        while (row < BOARD_SIZE)
        {
            int candy = board[row][column];
            int runStart = row;

            while (row < BOARD_SIZE && board[row][column] == candy)
                row++;

            int runLength = row - runStart;
            if (candy != 0 && runLength >= 3)
            {
                foundMatch = true;
                for (int matchRow = runStart; matchRow < row; matchRow++)
                    matched[matchRow][column] = true;
            }
        }
    }

    return foundMatch;
}

bool wouldCreateMatch()
{
    bool matched[BOARD_SIZE][BOARD_SIZE];
    return findMatches(matched);
}

void copyBoard(int source[BOARD_SIZE][BOARD_SIZE],
               int destination[BOARD_SIZE][BOARD_SIZE])
{
    for (int row = 0; row < BOARD_SIZE; row++)
        for (int column = 0; column < BOARD_SIZE; column++)
            destination[row][column] = source[row][column];
}

sf::Vector2f cellTopLeft(int row, int column)
{
    return {static_cast<float>(BOARD_X + column * CELL_SIZE),
            static_cast<float>(BOARD_Y + row * CELL_SIZE)};
}

sf::Color particleColorForCandy(int candy)
{
    switch (candy)
    {
        case 1: return sf::Color(255, 105, 132);
        case 2: return sf::Color(255, 170, 75);
        case 3: return sf::Color(255, 230, 95);
        case 4: return sf::Color(100, 240, 170);
        case 5: return sf::Color(105, 175, 255);
        case 6: return sf::Color(215, 140, 255);
        default: return sf::Color::White;
    }
}

void spawnCandyParticles(sf::Vector2f position, int candy)
{
    const int particlesPerCandy = 5;
    const float fullTurn = 6.2831853f;

    // Keep the effect bounded even if a large overlapping match is cleared.
    if (candyParticles.size() + particlesPerCandy > 320)
        return;

    for (int index = 0; index < particlesPerCandy; index++)
    {
        float angle = fullTurn * index / particlesPerCandy + candy * 0.18f;
        float speed = 34.f + index * 9.f;
        CandyParticle particle;
        particle.position = position;
        particle.velocity = {cos(angle) * speed, sin(angle) * speed - 12.f};
        particle.life = 0.44f + index * 0.025f;
        particle.maxLife = particle.life;
        particle.size = 2.1f + index * 0.6f;
        particle.color = particleColorForCandy(candy);
        candyParticles.push_back(particle);
    }
}

void updateCandyParticles(float deltaTime)
{
    for (size_t index = 0; index < candyParticles.size();)
    {
        CandyParticle& particle = candyParticles[index];
        particle.life -= deltaTime;

        if (particle.life <= 0.f)
        {
            particle = candyParticles.back();
            candyParticles.pop_back();
            continue;
        }

        particle.position += particle.velocity * deltaTime;
        particle.velocity *= max(0.f, 1.f - deltaTime * 2.6f);
        index++;
    }
}

void startSwapAnimation(int before[BOARD_SIZE][BOARD_SIZE],
                        int afterSwap[BOARD_SIZE][BOARD_SIZE],
                        bool invalidSwap, int points,
                        int row1, int column1, int row2, int column2)
{
    copyBoard(before, animationStart);
    copyBoard(afterSwap, animationSwapped);
    animationInvalidSwap = invalidSwap;
    animationRow1 = row1;
    animationColumn1 = column1;
    animationRow2 = row2;
    animationColumn2 = column2;
    animationScore = points;
    animationCascadeCount = invalidSwap ? 0 : lastCascadeCount;
    animationTime = 0.f;
    animationDuration = invalidSwap ? 0.30f : 0.18f;
    animationPhase = AnimationPhase::SWAP;
    animationActive = true;

    if (invalidSwap)
    {
        clearedPositions.clear();
        clearedCandyValues.clear();
    }

    scorePopupPosition = {BOARD_X + BOARD_SIZE * CELL_SIZE / 2.f,
                          BOARD_Y + BOARD_SIZE * CELL_SIZE / 2.f};
    if (!clearedPositions.empty())
    {
        scorePopupPosition = {0.f, 0.f};
        for (const sf::Vector2f& position : clearedPositions)
            scorePopupPosition += position;
        scorePopupPosition /= static_cast<float>(clearedPositions.size());
    }
}

void handleBoardClick(int row, int column)
{
    if (gameState != GameState::PLAYING || movesLeft == 0 || animationActive)
        return;

    if (selectedRow == -1)
    {
        selectedRow = row;
        selectedColumn = column;
        return;
    }

    if (!areAdjacent(selectedRow, selectedColumn, row, column))
    {
        selectedRow = row;
        selectedColumn = column;
        return;
    }

    int beforeSwap[BOARD_SIZE][BOARD_SIZE];
    copyBoard(board, beforeSwap);

    swapCandies(selectedRow, selectedColumn, row, column);

    int afterSwap[BOARD_SIZE][BOARD_SIZE];
    copyBoard(board, afterSwap);

    if (!wouldCreateMatch())
    {
        // An invalid swap is reversed and does not consume a move.
        swapCandies(selectedRow, selectedColumn, row, column);
        showInvalidSwapMessage();
        startSwapAnimation(beforeSwap, afterSwap, true, 0,
                           selectedRow, selectedColumn, row, column);
    }
    else
    {
        movesLeft--;
        int clearedCandies = resolveMatches();
        int points = clearedCandies * 10;
        score += points;

        bool terminalMove = score >= targetScore || movesLeft == 0;
        if (!terminalMove)
        {
            if (clearedCandies >= 5 || lastCascadeCount >= 2)
                queueAudioEvent(AudioEvent::COMBO_SHEESH);
            else
                queueAudioEvent(AudioEvent::MATCH_RIZZ);
        }

        startSwapAnimation(beforeSwap, afterSwap, false, points,
                           selectedRow, selectedColumn, row, column);

        // Results are checked only after the complete cascade has finished.
        if (score >= targetScore)
        {
            pendingResult = GameState::WIN;
            hasPendingResult = true;
        }
        else if (movesLeft == 0)
        {
            pendingResult = GameState::GAME_OVER;
            hasPendingResult = true;
        }
    }

    selectedRow = -1;
    selectedColumn = -1;
}

int resolveMatches()
{
    int totalCleared = 0;
    bool matched[BOARD_SIZE][BOARD_SIZE];
    clearedPositions.clear();
    clearedCandyValues.clear();
    lastCascadeCount = 0;

    while (findMatches(matched))
    {
        lastCascadeCount++;
        for (int row = 0; row < BOARD_SIZE; row++)
        {
            for (int column = 0; column < BOARD_SIZE; column++)
            {
                if (matched[row][column])
                {
                    sf::Vector2f position = {
                        static_cast<float>(BOARD_X + column * CELL_SIZE + CELL_SIZE / 2),
                        static_cast<float>(BOARD_Y + row * CELL_SIZE + CELL_SIZE / 2)};
                    clearedPositions.push_back(position);
                    clearedCandyValues.push_back(board[row][column]);
                    spawnCandyParticles(position, board[row][column]);
                    board[row][column] = 0;
                    totalCleared++;
                }
            }
        }

        // Move existing candies toward the bottom of each column.
        for (int column = 0; column < BOARD_SIZE; column++)
        {
            int writeRow = BOARD_SIZE - 1;

            for (int row = BOARD_SIZE - 1; row >= 0; row--)
            {
                if (board[row][column] != 0)
                {
                    board[writeRow][column] = board[row][column];

                    if (writeRow != row)
                        board[row][column] = 0;

                    writeRow--;
                }
            }

            // Empty cells left above the fallen candies receive new candies.
            for (int row = writeRow; row >= 0; row--)
                board[row][column] = randomCandy();
        }
    }

    return totalCleared;
}

void drawPanel(sf::RenderWindow& window, float x, float y, float width,
               float height, sf::Color fill, sf::Color outline)
{
    sf::RectangleShape shadow;
    shadow.setSize({width, height});
    shadow.setPosition({x + 5.f, y + 6.f});
    shadow.setFillColor(sf::Color(0, 0, 0, 100));
    window.draw(shadow);

    sf::RectangleShape panel;
    panel.setSize({width, height});
    panel.setPosition({x, y});
    panel.setFillColor(fill);
    panel.setOutlineThickness(2.f);
    panel.setOutlineColor(outline);
    window.draw(panel);

    sf::RectangleShape topLine;
    topLine.setSize({width - 16.f, 2.f});
    topLine.setPosition({x + 8.f, y + 7.f});
    topLine.setFillColor(sf::Color(255, 255, 255, 55));
    window.draw(topLine);
}

void drawSparkle(sf::RenderWindow& window, float x, float y, float size,
                 sf::Color color)
{
    float pulse = 0.72f + 0.28f * sin(visualTime * 2.4f + x * 0.03f);
    color.a = static_cast<uint8_t>(color.a * pulse);

    sf::CircleShape center(size * 0.22f);
    center.setPosition({x - size * 0.22f, y - size * 0.22f});
    center.setFillColor(color);
    window.draw(center);

    sf::RectangleShape vertical;
    vertical.setSize({size * 0.13f, size});
    vertical.setPosition({x - size * 0.065f, y - size / 2.f});
    vertical.setFillColor(color);
    window.draw(vertical);

    sf::RectangleShape horizontal;
    horizontal.setSize({size, size * 0.13f});
    horizontal.setPosition({x - size / 2.f, y - size * 0.065f});
    horizontal.setFillColor(color);
    window.draw(horizontal);
}

void drawAmbientParticle(sf::RenderWindow& window, sf::Vector2f origin,
                         float size, float phase, float speed,
                         sf::Color color)
{
    float driftX = sin(visualTime * speed + phase) * 7.f;
    float driftY = cos(visualTime * speed * 0.73f + phase) * 5.f;
    float pulse = 0.55f + 0.45f *
        (0.5f + 0.5f * sin(visualTime * speed * 1.4f + phase));
    color.a = static_cast<uint8_t>(color.a * pulse);

    sf::CircleShape glow(size * 2.2f, 24);
    glow.setPosition({origin.x + driftX - size * 2.2f,
                      origin.y + driftY - size * 2.2f});
    glow.setFillColor(sf::Color(color.r, color.g, color.b,
                                static_cast<uint8_t>(color.a * 0.16f)));
    window.draw(glow);

    sf::CircleShape particle(size, 20);
    particle.setPosition({origin.x + driftX - size,
                          origin.y + driftY - size});
    particle.setFillColor(color);
    window.draw(particle);
}

void drawCandyParticles(sf::RenderWindow& window)
{
    for (const CandyParticle& particle : candyParticles)
    {
        float lifeRatio = particle.life / particle.maxLife;
        uint8_t alpha = static_cast<uint8_t>(255.f * min(1.f, lifeRatio * 2.f));
        sf::CircleShape glow(particle.size * 2.2f, 16);
        glow.setPosition({particle.position.x - particle.size * 2.2f,
                          particle.position.y - particle.size * 2.2f});
        glow.setFillColor(sf::Color(particle.color.r, particle.color.g,
                                    particle.color.b,
                                    static_cast<uint8_t>(alpha * 0.16f)));
        window.draw(glow);

        sf::CircleShape dot(particle.size, 16);
        dot.setPosition({particle.position.x - particle.size,
                         particle.position.y - particle.size});
        dot.setFillColor(sf::Color(particle.color.r, particle.color.g,
                                   particle.color.b, alpha));
        window.draw(dot);

        // Small crossing glints make the burst feel like sparkling sugar.
        sf::RectangleShape glint;
        glint.setSize({particle.size * 0.7f, particle.size * 2.8f});
        glint.setPosition({particle.position.x - particle.size * 0.35f,
                           particle.position.y - particle.size * 1.4f});
        glint.setFillColor(sf::Color(255, 255, 255,
                                     static_cast<uint8_t>(alpha * 0.55f)));
        window.draw(glint);

        glint.setSize({particle.size * 2.8f, particle.size * 0.7f});
        glint.setPosition({particle.position.x - particle.size * 1.4f,
                           particle.position.y - particle.size * 0.35f});
        window.draw(glint);
    }
}

float smoothStep(float value)
{
    value = max(0.f, min(1.f, value));
    return value * value * (3.f - 2.f * value);
}

bool cellHasPopEffect(int row, int column)
{
    sf::Vector2f center = {
        static_cast<float>(BOARD_X + column * CELL_SIZE + CELL_SIZE / 2),
        static_cast<float>(BOARD_Y + row * CELL_SIZE + CELL_SIZE / 2)};

    for (const sf::Vector2f& position : clearedPositions)
    {
        if (position == center)
            return true;
    }
    return false;
}

void drawCandyPiece(sf::RenderWindow& window, int candy,
                    float x, float y, float scale = 1.f,
                    uint8_t alpha = 255,
                    sf::Vector2f deformation = {1.f, 1.f})
{
    if (candy <= 0 || candy > CANDY_TYPES || !candyTexturesLoaded)
        return;

    const sf::Texture& texture = candyTextures[candy];
    sf::Vector2u textureSize = texture.getSize();
    if (textureSize.x == 0 || textureSize.y == 0)
        return;

    // Fit the complete transparent PNG into a 60-pixel square without
    // stretching it.  The source artwork remains sharp and keeps its aspect
    // ratio, including the naturally tall green pill sprite.
    float fitSize = 60.f * scale;
    float spriteScale = min(fitSize / static_cast<float>(textureSize.x),
                            fitSize / static_cast<float>(textureSize.y));
    float drawnWidth = textureSize.x * spriteScale * deformation.x;
    float drawnHeight = textureSize.y * spriteScale * deformation.y;

    sf::Sprite sprite(texture);
    sprite.setScale({spriteScale * deformation.x,
                     spriteScale * deformation.y});
    sprite.setPosition({x + (CELL_SIZE - drawnWidth) / 2.f,
                        y + (CELL_SIZE - drawnHeight) / 2.f});
    sprite.setColor(sf::Color(255, 255, 255, alpha));
    window.draw(sprite);
}

void drawBoardBackground(sf::RenderWindow& window)
{
    sf::RectangleShape boardSurface;
    boardSurface.setSize({static_cast<float>(BOARD_SIZE * CELL_SIZE),
                          static_cast<float>(BOARD_SIZE * CELL_SIZE)});
    boardSurface.setPosition({static_cast<float>(BOARD_X),
                              static_cast<float>(BOARD_Y)});
    boardSurface.setFillColor(sf::Color(13, 17, 47));
    window.draw(boardSurface);

    // A restrained top-to-bottom lighting layer gives the board a little
    // depth while keeping the candy sprites as the visual focus.
    sf::RectangleShape boardLight;
    boardLight.setSize({560.f, 185.f});
    boardLight.setPosition({20.f, 100.f});
    boardLight.setFillColor(sf::Color(47, 43, 102, 34));
    window.draw(boardLight);

    for (int row = 0; row < BOARD_SIZE; row++)
    {
        for (int column = 0; column < BOARD_SIZE; column++)
        {
            sf::RectangleShape cell;
            cell.setSize({static_cast<float>(CELL_SIZE - 1),
                          static_cast<float>(CELL_SIZE - 1)});
            cell.setPosition({static_cast<float>(BOARD_X + column * CELL_SIZE),
                              static_cast<float>(BOARD_Y + row * CELL_SIZE)});
            cell.setFillColor((row + column) % 2 == 0
                ? sf::Color(22, 27, 64)
                : sf::Color(27, 32, 73));
            window.draw(cell);
        }
    }

    // One-pixel dividers keep the grid legible without making it look heavy.
    for (int index = 1; index < BOARD_SIZE; index++)
    {
        sf::RectangleShape vertical;
        vertical.setSize({1.f, static_cast<float>(BOARD_SIZE * CELL_SIZE)});
        vertical.setPosition({static_cast<float>(BOARD_X + index * CELL_SIZE),
                              static_cast<float>(BOARD_Y)});
        vertical.setFillColor(sf::Color(113, 118, 182, 62));
        window.draw(vertical);

        sf::RectangleShape horizontal;
        horizontal.setSize({static_cast<float>(BOARD_SIZE * CELL_SIZE), 1.f});
        horizontal.setPosition({static_cast<float>(BOARD_X),
                                static_cast<float>(BOARD_Y + index * CELL_SIZE)});
        horizontal.setFillColor(sf::Color(113, 118, 182, 62));
        window.draw(horizontal);
    }
}

void drawBoardPanel(sf::RenderWindow& window)
{
    // The board itself remains exactly 560x560 at (20,100). These layers add
    // depth outside that area without changing gameplay coordinates.
    sf::RectangleShape outerGlow;
    outerGlow.setSize({574.f, 574.f});
    outerGlow.setPosition({13.f, 93.f});
    outerGlow.setFillColor(sf::Color::Transparent);
    outerGlow.setOutlineThickness(4.f);
    outerGlow.setOutlineColor(sf::Color(108, 96, 220, 18));
    window.draw(outerGlow);

    sf::RectangleShape shadow;
    shadow.setSize({568.f, 568.f});
    shadow.setPosition({19.f, 100.f});
    shadow.setFillColor(sf::Color(3, 5, 18, 155));
    window.draw(shadow);

    sf::RectangleShape frame;
    frame.setSize({568.f, 568.f});
    frame.setPosition({16.f, 96.f});
    frame.setFillColor(sf::Color(15, 18, 48));
    frame.setOutlineThickness(2.f);
    frame.setOutlineColor(sf::Color(126, 132, 218, 205));
    window.draw(frame);

    sf::RectangleShape frameAccent;
    frameAccent.setSize({560.f, 1.f});
    frameAccent.setPosition({20.f, 97.f});
    frameAccent.setFillColor(sf::Color(224, 220, 255, 68));
    window.draw(frameAccent);

    sf::RectangleShape frameBase;
    frameBase.setSize({560.f, 1.f});
    frameBase.setPosition({20.f, 658.f});
    frameBase.setFillColor(sf::Color(83, 90, 170, 105));
    window.draw(frameBase);
}

void drawGameplayBackground(sf::RenderWindow& window)
{
    window.clear(sf::Color(11, 14, 38));

    sf::RectangleShape upperGlow;
    upperGlow.setSize({WINDOW_WIDTH * 1.f, 112.f});
    upperGlow.setPosition({0.f, 0.f});
    upperGlow.setFillColor(sf::Color(35, 27, 82));
    window.draw(upperGlow);

    sf::CircleShape leftGlow(170.f);
    leftGlow.setPosition({-135.f, 425.f});
    leftGlow.setFillColor(sf::Color(35, 65, 135, 55));
    window.draw(leftGlow);

    sf::CircleShape rightGlow(200.f);
    rightGlow.setPosition({420.f, -150.f});
    rightGlow.setFillColor(sf::Color(102, 45, 145, 55));
    window.draw(rightGlow);

    sf::RectangleShape boardHalo;
    boardHalo.setSize({586.f, 586.f});
    boardHalo.setPosition({7.f, 87.f});
    boardHalo.setFillColor(sf::Color(70, 66, 155, 10));
    boardHalo.setOutlineThickness(7.f);
    boardHalo.setOutlineColor(sf::Color(99, 85, 210, 18));
    window.draw(boardHalo);

    sf::RectangleShape boardHaloInner;
    boardHaloInner.setSize({578.f, 578.f});
    boardHaloInner.setPosition({11.f, 91.f});
    boardHaloInner.setFillColor(sf::Color::Transparent);
    boardHaloInner.setOutlineThickness(3.f);
    boardHaloInner.setOutlineColor(sf::Color(143, 118, 244, 18));
    window.draw(boardHaloInner);

    const sf::Vector2f ambientPositions[] = {
        {18.f, 150.f}, {581.f, 188.f}, {9.f, 394.f}, {590.f, 468.f},
        {105.f, 674.f}, {310.f, 678.f}, {505.f, 674.f}, {150.f, 91.f},
        {430.f, 91.f}
    };
    const float ambientSizes[] = {2.0f, 2.6f, 1.8f, 2.2f, 1.7f,
                                  2.1f, 1.8f, 1.5f, 1.9f};
    const float ambientPhases[] = {0.1f, 1.4f, 2.8f, 3.9f, 0.8f,
                                   2.1f, 4.6f, 1.9f, 5.2f};
    for (int index = 0; index < 9; index++)
    {
        sf::Color color = index % 2 == 0
            ? sf::Color(164, 174, 255, 120)
            : sf::Color(229, 176, 255, 105);
        drawAmbientParticle(window, ambientPositions[index],
                            ambientSizes[index], ambientPhases[index],
                            0.45f + index * 0.035f, color);
    }

    const sf::Vector2f sparklePositions[] = {
        {34.f, 91.f}, {574.f, 108.f}, {82.f, 642.f}, {532.f, 648.f},
        {165.f, 94.f}, {455.f, 92.f}
    };
    for (const sf::Vector2f& position : sparklePositions)
        drawSparkle(window, position.x, position.y, 8.f,
                    sf::Color(220, 205, 255, 150));
}

void drawBoard(sf::RenderWindow& window)
{
    drawBoardPanel(window);
    drawBoardBackground(window);

    if (animationActive && animationPhase == AnimationPhase::SWAP)
    {
        for (int row = 0; row < BOARD_SIZE; row++)
        {
            for (int column = 0; column < BOARD_SIZE; column++)
            {
                bool moving = (row == animationRow1 && column == animationColumn1) ||
                              (row == animationRow2 && column == animationColumn2);
                if (!moving && animationStart[row][column] != 0)
                    drawCandyPiece(window, animationStart[row][column],
                                   static_cast<float>(BOARD_X + column * CELL_SIZE),
                                   static_cast<float>(BOARD_Y + row * CELL_SIZE));
            }
        }

        float progress = smoothStep(animationTime / animationDuration);
        if (animationInvalidSwap)
        {
            float outAndBack = animationTime / animationDuration;
            if (outAndBack < 0.5f)
                progress = smoothStep(outAndBack * 2.f);
            else
                progress = smoothStep((1.f - outAndBack) * 2.f);
        }

        sf::Vector2f firstStart = cellTopLeft(animationRow1, animationColumn1);
        sf::Vector2f firstEnd = cellTopLeft(animationRow2, animationColumn2);
        sf::Vector2f secondStart = firstEnd;
        sf::Vector2f secondEnd = firstStart;
        sf::Vector2f firstPosition = firstStart + (firstEnd - firstStart) * progress;
        sf::Vector2f secondPosition = secondStart + (secondEnd - secondStart) * progress;

        drawCandyPiece(window, animationStart[animationRow1][animationColumn1],
                       firstPosition.x, firstPosition.y);
        drawCandyPiece(window, animationStart[animationRow2][animationColumn2],
                       secondPosition.x, secondPosition.y);
    }
    else
    {
        float offsetY = 0.f;
        if (animationActive && animationPhase == AnimationPhase::FALL)
        {
            float rawProgress = max(0.f, min(1.f,
                animationTime / animationDuration));
            float progress = smoothStep(rawProgress);
            float landingBounce = sin(rawProgress * 6.2831853f) *
                                  (1.f - progress) * 4.f;
            offsetY = -45.f * (1.f - progress) + landingBounce;
        }

        for (int row = 0; row < BOARD_SIZE; row++)
        {
            for (int column = 0; column < BOARD_SIZE; column++)
            {
                if (board[row][column] != 0 &&
                    !(animationActive && animationPhase == AnimationPhase::POP &&
                      cellHasPopEffect(row, column)))
                    drawCandyPiece(window, board[row][column],
                                   static_cast<float>(BOARD_X + column * CELL_SIZE),
                                   static_cast<float>(BOARD_Y + row * CELL_SIZE) + offsetY);
            }
        }
    }

    if (animationActive && animationPhase == AnimationPhase::POP)
    {
        float progress = smoothStep(animationTime / animationDuration);
        float squash = sin(progress * 3.1415926f);
        float spriteScale = 1.f - progress * 0.58f;
        sf::Vector2f squashScale = {1.f + squash * 0.16f,
                                    1.f - squash * 0.24f};
        uint8_t alpha = static_cast<uint8_t>(255.f * (1.f - progress));

        for (size_t index = 0; index < clearedPositions.size(); index++)
        {
            const sf::Vector2f& position = clearedPositions[index];
            int candy = index < clearedCandyValues.size()
                ? clearedCandyValues[index] : 0;
            drawCandyPiece(window, candy,
                           position.x - CELL_SIZE / 2.f,
                           position.y - CELL_SIZE / 2.f,
                           spriteScale, alpha, squashScale);

            float radius = 27.f * (1.f - progress);
            sf::CircleShape popGlow(radius, 32);
            popGlow.setPosition({position.x - radius, position.y - radius});
            popGlow.setFillColor(sf::Color(255, 245, 180,
                                           static_cast<uint8_t>(alpha * 0.20f)));
            popGlow.setOutlineThickness(2.f);
            popGlow.setOutlineColor(sf::Color(255, 224, 130, alpha));
            window.draw(popGlow);
        }

        if (animationCascadeCount > 1)
        {
            uint8_t comboAlpha = static_cast<uint8_t>(
                210.f * (1.f - progress));
            drawText(window, "CASCADE x" + to_string(animationCascadeCount),
                     scorePopupPosition.x - 45.f,
                     scorePopupPosition.y + 26.f - progress * 20.f,
                     13, sf::Color(210, 190, 255, comboAlpha));
        }
    }

    drawCandyParticles(window);

    if (animationActive && animationScore > 0)
    {
        float progress = min(1.f, animationTime / 0.60f);
        uint8_t alpha = static_cast<uint8_t>(255.f * (1.f - progress));
        drawText(window, "+" + to_string(animationScore),
                 scorePopupPosition.x - 22.f,
                 scorePopupPosition.y - progress * 36.f,
                 22, sf::Color(255, 235, 120, alpha));
    }

    if (!animationActive && selectedRow >= 0 && selectedColumn >= 0)
    {
        int row = selectedRow;
        int column = selectedColumn;
        float pulse = 0.5f + 0.5f * sin(visualTime * 4.2f);
        sf::RectangleShape selectionGlow;
        selectionGlow.setSize({static_cast<float>(CELL_SIZE - 2),
                               static_cast<float>(CELL_SIZE - 2)});
        selectionGlow.setPosition({static_cast<float>(BOARD_X + column * CELL_SIZE + 1),
                                   static_cast<float>(BOARD_Y + row * CELL_SIZE + 1)});
        selectionGlow.setFillColor(sf::Color::Transparent);
        selectionGlow.setOutlineThickness(5.f + pulse * 2.f);
        selectionGlow.setOutlineColor(sf::Color(255, 245, 150,
                                                 static_cast<uint8_t>(55 + pulse * 55)));
        window.draw(selectionGlow);

        sf::RectangleShape selection;
        selection.setSize({static_cast<float>(CELL_SIZE - 6),
                           static_cast<float>(CELL_SIZE - 6)});
        selection.setPosition({static_cast<float>(BOARD_X + column * CELL_SIZE + 3),
                               static_cast<float>(BOARD_Y + row * CELL_SIZE + 3)});
        selection.setFillColor(sf::Color::Transparent);
        selection.setOutlineThickness(3.f + pulse);
        selection.setOutlineColor(sf::Color(255, 248, 190,
                                             static_cast<uint8_t>(190 + pulse * 65)));
        window.draw(selection);
    }

    if (!animationActive && hoveredRow >= 0 && hoveredColumn >= 0 &&
        (hoveredRow != selectedRow || hoveredColumn != selectedColumn))
    {
        sf::RectangleShape hover;
        hover.setSize({static_cast<float>(CELL_SIZE - 8),
                       static_cast<float>(CELL_SIZE - 8)});
        hover.setPosition({static_cast<float>(BOARD_X + hoveredColumn * CELL_SIZE + 4),
                           static_cast<float>(BOARD_Y + hoveredRow * CELL_SIZE + 4)});
        hover.setFillColor(sf::Color::Transparent);
        hover.setOutlineThickness(2.f);
        hover.setOutlineColor(sf::Color(220, 230, 255, 130));
        window.draw(hover);
    }
}

void drawGameplayMessage(sf::RenderWindow& window)
{
    if (gameplayMessageTime <= 0.f)
        return;

    sf::RectangleShape messagePanel;
    messagePanel.setSize({580.f, 30.f});
    messagePanel.setPosition({10.f, 645.f});
    messagePanel.setFillColor(sf::Color(25, 25, 55, 225));
    messagePanel.setOutlineThickness(2.f);
    messagePanel.setOutlineColor(sf::Color(245, 150, 190));
    window.draw(messagePanel);
    drawText(window, gameplayMessage, 150.f, 650.f, 15,
             sf::Color(255, 225, 145));
}

void updateAnimation(float deltaTime)
{
    if (!animationActive)
        return;

    animationTime += deltaTime;

    if (animationTime < animationDuration)
        return;

    if (animationPhase == AnimationPhase::SWAP && !animationInvalidSwap)
    {
        animationPhase = AnimationPhase::POP;
        animationTime = 0.f;
        animationDuration = 0.22f;
    }
    else if (animationPhase == AnimationPhase::POP)
    {
        animationPhase = AnimationPhase::FALL;
        animationTime = 0.f;
        animationDuration = 0.22f;
    }
    else
    {
        animationPhase = AnimationPhase::NONE;
        animationActive = false;
        animationTime = 0.f;

        if (hasPendingResult)
        {
            gameState = pendingResult;
            hasPendingResult = false;
            if (gameState == GameState::WIN)
            {
                recordWinOnLeaderboard();
                if (!resultAudioPlayed)
                {
                    queueAudioEvent(isNewAllTimeRecord
                        ? AudioEvent::RECORD_GIGACHAD
                        : AudioEvent::VICTORY_LETS_GO);
                    resultAudioPlayed = true;
                }
            }
            else if (gameState == GameState::GAME_OVER &&
                     !resultAudioPlayed)
            {
                isNewAllTimeRecord = currentScoreWouldSetNewRecord();
                queueAudioEvent(isNewAllTimeRecord
                    ? AudioEvent::RECORD_GIGACHAD
                    : AudioEvent::GAME_OVER_FINE);
                resultAudioPlayed = true;
            }
            deleteSave();
        }
    }
}

void loadFont()
{
    const string fontPaths[] = {
        "/usr/share/fonts/TTF/OpenSans-Regular.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
        "arial.ttf"
    };

    for (const string& path : fontPaths)
    {
        if (gameFont.openFromFile(path))
        {
            fontLoaded = true;
            return;
        }
    }
}

void drawText(sf::RenderWindow& window, const string& message,
              float x, float y, unsigned int size, sf::Color color)
{
    if (!fontLoaded)
        return;

    unsigned int glyphSize = static_cast<unsigned int>(ceil(
        size * textRenderScale));
    sf::Text text(gameFont, message, glyphSize);
    text.setScale({1.f / textRenderScale, 1.f / textRenderScale});
    text.setPosition({x, y});
    text.setFillColor(color);
    window.draw(text);
}

void drawCenteredText(sf::RenderWindow& window, const string& message,
                      float centerX, float y, unsigned int size,
                      sf::Color color)
{
    if (!fontLoaded)
        return;

    unsigned int glyphSize = static_cast<unsigned int>(ceil(
        size * textRenderScale));
    sf::Text text(gameFont, message, glyphSize);
    sf::FloatRect bounds = text.getLocalBounds();
    text.setScale({1.f / textRenderScale, 1.f / textRenderScale});
    text.setPosition({centerX - bounds.position.x / textRenderScale -
                          bounds.size.x / textRenderScale / 2.f,
                      y});
    text.setFillColor(color);
    window.draw(text);
}

void drawHud(sf::RenderWindow& window)
{
    // A separate, shallow player strip keeps identity above the compact HUD.
    // It has no shadow, so it cannot overlap or visually merge with the HUD.
    sf::RectangleShape playerStrip;
    playerStrip.setSize({HUD_WIDTH, 20.f});
    playerStrip.setPosition({HUD_X, 5.f});
    playerStrip.setFillColor(sf::Color(25, 24, 61, 245));
    playerStrip.setOutlineThickness(1.f);
    playerStrip.setOutlineColor(sf::Color(103, 105, 183));
    window.draw(playerStrip);
    drawText(window, "CANDY CRUSH", 31.f, 8.f, 12,
             sf::Color(255, 219, 142));
    drawText(window, "PLAYER  " + playerName, 188.f, 8.f, 12,
             sf::Color(224, 220, 250));

    // Five equal 112-pixel columns: the centre positions are shared by both
    // labels and values, so the HUD stays symmetrical and unclipped.
    sf::RectangleShape hudShadow;
    hudShadow.setSize({HUD_WIDTH, HUD_HEIGHT});
    hudShadow.setPosition({HUD_X + 3.f, HUD_Y + 3.f});
    hudShadow.setFillColor(sf::Color(3, 5, 18, 170));
    window.draw(hudShadow);

    sf::RectangleShape hudPanel;
    hudPanel.setSize({HUD_WIDTH, HUD_HEIGHT});
    hudPanel.setPosition({HUD_X, HUD_Y});
    hudPanel.setFillColor(sf::Color(24, 28, 67));
    hudPanel.setOutlineThickness(2.f);
    hudPanel.setOutlineColor(sf::Color(119, 127, 211));
    window.draw(hudPanel);

    sf::RectangleShape hudAccent;
    hudAccent.setSize({HUD_WIDTH - 16.f, 1.f});
    hudAccent.setPosition({HUD_X + 8.f, HUD_Y + 5.f});
    hudAccent.setFillColor(sf::Color(224, 220, 255, 70));
    window.draw(hudAccent);

    const float statisticCenter[] = {76.f, 188.f, 300.f, 412.f, 524.f};
    const string labels[] = {"SCORE", "TARGET", "MOVES", "TIME", "SOUND"};
    for (int index = 0; index < 5; index++)
        drawCenteredText(window, labels[index], statisticCenter[index], 38.f, 10,
                         sf::Color(182, 191, 226));

    drawCenteredText(window, to_string(score), statisticCenter[0], 49.f, 18,
                     sf::Color(255, 220, 100));
    drawCenteredText(window, to_string(targetScore), statisticCenter[1], 49.f, 18,
                     sf::Color(160, 220, 255));
    drawCenteredText(window, to_string(movesLeft), statisticCenter[2], 49.f, 18,
                     sf::Color(255, 170, 210));
    drawCenteredText(window, formatTime(elapsedSeconds), statisticCenter[3], 49.f, 18,
                     sf::Color(170, 240, 195));

    // The status is one readable phrase, never a clipped single-letter flag.
    drawCenteredText(window, audioMuted ? "Muted" : "Sound On",
                     statisticCenter[4], 49.f, 13,
                     audioMuted ? sf::Color(255, 166, 190)
                                : sf::Color(180, 230, 205));

    float progress = targetScore > 0
        ? min(1.f, static_cast<float>(score) / targetScore)
        : 1.f;
    sf::RectangleShape progressBackground;
    progressBackground.setSize({516.f, 3.f});
    progressBackground.setPosition({42.f, 81.f});
    progressBackground.setFillColor(sf::Color(18, 20, 45));
    window.draw(progressBackground);

    sf::RectangleShape progressBar;
    progressBar.setSize({516.f * progress, 3.f});
    progressBar.setPosition({42.f, 81.f});
    progressBar.setFillColor(sf::Color(110, 230, 175));
    window.draw(progressBar);
}

bool pointInside(float x, float y, float width, float height, sf::Vector2f point)
{
    return point.x >= x && point.x <= x + width &&
           point.y >= y && point.y <= y + height;
}

void drawButton(sf::RenderWindow& window, const string& label,
                float x, float y, bool highlighted, bool enabled = true)
{
    sf::RectangleShape shadow;
    shadow.setSize({260.f, 52.f});
    shadow.setPosition({x + 4.f, y + 5.f});
    shadow.setFillColor(sf::Color(0, 0, 0, 95));
    window.draw(shadow);

    sf::RectangleShape button;
    button.setSize({260.f, 52.f});
    button.setPosition({x, y});
    button.setFillColor(!enabled
        ? sf::Color(70, 70, 85)
        : highlighted ? sf::Color(230, 115, 175) : sf::Color(75, 85, 135));
    button.setOutlineThickness(3.f);
    button.setOutlineColor(!enabled
        ? sf::Color(100, 100, 110)
        : highlighted ? sf::Color::White : sf::Color(135, 150, 220));
    window.draw(button);

    drawText(window, label, x + 26.f, y + 13.f, 20,
             enabled ? sf::Color::White : sf::Color(155, 155, 165));
}

void drawMenu(sf::RenderWindow& window)
{
    bool continueAvailable = saveExistsAndIsValid();

    window.clear(sf::Color(16, 16, 42));

    sf::RectangleShape sky;
    sky.setSize({600.f, 680.f});
    sky.setFillColor(sf::Color(29, 22, 66));
    window.draw(sky);

    sf::CircleShape backgroundGlow(170.f);
    backgroundGlow.setPosition({-70.f, -70.f});
    backgroundGlow.setFillColor(sf::Color(126, 58, 150, 90));
    window.draw(backgroundGlow);

    sf::CircleShape backgroundGlow2(220.f);
    backgroundGlow2.setPosition({390.f, 455.f});
    backgroundGlow2.setFillColor(sf::Color(44, 91, 170, 90));
    window.draw(backgroundGlow2);

    const sf::Vector2f menuAmbientPositions[] = {
        {72.f, 132.f}, {531.f, 145.f}, {55.f, 366.f}, {548.f, 390.f},
        {96.f, 596.f}, {508.f, 612.f}
    };
    for (int index = 0; index < 6; index++)
    {
        drawAmbientParticle(window, menuAmbientPositions[index],
                            1.7f + (index % 2) * 0.8f,
                            0.6f + index * 0.9f, 0.38f + index * 0.04f,
                            index % 2 == 0
                                ? sf::Color(172, 166, 255, 110)
                                : sf::Color(255, 202, 150, 105));
    }

    drawCandyPiece(window, 1, 22.f, 46.f, 0.72f, 210);
    drawCandyPiece(window, 2, 505.f, 70.f, 0.68f, 210);
    drawCandyPiece(window, 4, 30.f, 552.f, 0.62f, 180);
    drawCandyPiece(window, 6, 505.f, 535.f, 0.75f, 190);
    drawSparkle(window, 116.f, 74.f, 10.f, sf::Color(255, 235, 160, 180));
    drawSparkle(window, 486.f, 178.f, 8.f, sf::Color(220, 205, 255, 180));
    drawSparkle(window, 86.f, 475.f, 7.f, sf::Color(170, 235, 255, 160));
    drawSparkle(window, 527.f, 455.f, 11.f, sf::Color(255, 220, 170, 170));

    drawPanel(window, 120.f, 184.f, 360.f, 304.f,
              sf::Color(26, 25, 62, 235), sf::Color(143, 121, 220));

    drawText(window, "CANDY CRUSH", 153.f, 92.f, 42, sf::Color(70, 33, 95));
    drawText(window, "CANDY CRUSH", 150.f, 88.f, 42, sf::Color(255, 214, 130));
    drawText(window, "ENCHANTED CANDY KINGDOM", 184.f, 143.f, 13,
             sf::Color(210, 196, 255));
    drawText(window, "Match candies, make combos, reach the target!",
             92.f, 161.f, 16, sf::Color(220, 220, 245));

    drawButton(window, "New Game", 170.f, 205.f, menuSelection == 0);
    drawButton(window, continueAvailable ? "Continue" : "Continue (unavailable)",
               170.f, 275.f, menuSelection == 1, continueAvailable);
    drawButton(window, "Leaderboard", 170.f, 345.f, menuSelection == 2);
    drawButton(window, "Exit", 170.f, 415.f, menuSelection == 3);

    drawText(window, "Up/Down + Enter or click a button", 155.f, 495.f, 16,
             sf::Color(190, 200, 230));
    drawText(window, "During a game: P = Pause, Escape = Save and Menu", 88.f, 525.f,
             15, sf::Color(190, 200, 230));
    drawText(window, "F11 = Fullscreen / Windowed", 190.f, 555.f, 15,
             sf::Color(190, 200, 230));
    drawText(window, audioLoaded ? "M = Mute / Unmute sounds" : "Audio assets unavailable",
             190.f, 580.f, 15, sf::Color(190, 200, 230));

    if (!menuMessage.empty())
        drawText(window, menuMessage, 90.f, 610.f, 16, sf::Color(255, 190, 120));

    window.display();
}

void drawNameEntry(sf::RenderWindow& window)
{
    window.clear(sf::Color(21, 18, 52));
    sf::CircleShape glow(230.f);
    glow.setPosition({-80.f, 105.f});
    glow.setFillColor(sf::Color(96, 49, 132, 90));
    window.draw(glow);
    drawCandyPiece(window, 3, 26.f, 82.f, 0.72f, 210);
    drawCandyPiece(window, 5, 510.f, 92.f, 0.70f, 210);
    drawSparkle(window, 102.f, 176.f, 9.f, sf::Color(255, 230, 160, 180));
    drawSparkle(window, 505.f, 232.f, 8.f, sf::Color(210, 210, 255, 170));

    drawPanel(window, 72.f, 142.f, 456.f, 390.f,
              sf::Color(30, 27, 70, 245), sf::Color(145, 123, 225));
    drawText(window, "NEW GAME", 206.f, 174.f, 36, sf::Color(255, 214, 130));
    drawText(window, "Choose your kingdom name", 176.f, 224.f, 20,
             sf::Color(225, 220, 250));

    sf::RectangleShape inputBox;
    inputBox.setSize({360.f, 62.f});
    inputBox.setPosition({120.f, 276.f});
    inputBox.setFillColor(sf::Color(45, 43, 91));
    inputBox.setOutlineThickness(4.f);
    inputBox.setOutlineColor(sf::Color(245, 150, 205));
    window.draw(inputBox);
    drawText(window, nameInput + "_", 143.f, 293.f, 25, sf::Color::White);
    drawText(window, to_string(nameInput.size()) + "/12 characters", 224.f, 350.f,
             15, sf::Color(190, 200, 230));
    drawText(window, "Type normally  |  Backspace to edit  |  Enter to play",
             117.f, 410.f, 15, sf::Color(200, 198, 230));
    drawText(window, "Escape = cancel", 226.f, 440.f, 15, sf::Color(190, 200, 230));
    if (!nameEntryMessage.empty())
        drawText(window, nameEntryMessage, 145.f, 482.f, 17, sf::Color(255, 190, 120));
    window.display();
}

void drawLeaderboard(sf::RenderWindow& window)
{
    window.clear(sf::Color(18, 17, 47));
    sf::CircleShape glow(220.f);
    glow.setPosition({355.f, -100.f});
    glow.setFillColor(sf::Color(105, 48, 135, 75));
    window.draw(glow);
    drawSparkle(window, 60.f, 74.f, 10.f, sf::Color(255, 228, 160, 180));
    drawSparkle(window, 535.f, 98.f, 8.f, sf::Color(200, 215, 255, 175));
    drawPanel(window, 38.f, 28.f, 524.f, 554.f,
              sf::Color(28, 26, 65, 245), sf::Color(143, 123, 224));

    drawText(window, "LEADERBOARD", 172.f, 55.f, 36, sf::Color(255, 214, 130));
    drawText(window, "Fastest candy kingdom victories", 175.f, 99.f, 14,
             sf::Color(202, 198, 235));
    drawText(window, "RANK", 65.f, 133.f, 13, sf::Color(180, 190, 225));
    drawText(window, "PLAYER", 140.f, 133.f, 13, sf::Color(180, 190, 225));
    drawText(window, "TIME", 390.f, 133.f, 13, sf::Color(180, 190, 225));
    drawText(window, "SCORE", 480.f, 133.f, 13, sf::Color(180, 190, 225));

    if (leaderboardEntries.empty())
    {
        drawText(window, "No recorded wins yet. Be the first!", 135.f, 270.f, 20,
                 sf::Color::White);
    }
    else
    {
        for (size_t index = 0; index < leaderboardEntries.size(); index++)
        {
            const LeaderboardEntry& entry = leaderboardEntries[index];
            float y = 160.f + static_cast<float>(index) * 38.f;
            sf::RectangleShape row;
            row.setSize({482.f, 31.f});
            row.setPosition({58.f, y - 4.f});
            row.setFillColor(index % 2 == 0
                ? sf::Color(55, 49, 100, 120)
                : sf::Color(39, 36, 80, 120));
            window.draw(row);

            sf::Color rankColor = sf::Color::White;
            if (index == 0)
                rankColor = sf::Color(255, 220, 105);
            else if (index == 1)
                rankColor = sf::Color(215, 225, 245);
            else if (index == 2)
                rankColor = sf::Color(235, 170, 125);

            drawText(window, to_string(index + 1), 70.f, y, 18, rankColor);
            drawText(window, entry.username, 140.f, y, 18,
                     entry.username == playerName && !playerName.empty()
                         ? sf::Color(255, 205, 230) : sf::Color::White);
            drawText(window, formatTime(entry.timeSeconds), 390.f, y, 18,
                     sf::Color(170, 235, 195));
            drawText(window, to_string(entry.score), 480.f, y, 18,
                     sf::Color(255, 220, 120));
        }
    }

    if (!leaderboardMessage.empty())
        drawText(window, leaderboardMessage, 105.f, 570.f, 15, sf::Color(255, 190, 120));
    drawButton(window, "Back", 170.f, 610.f, false);
    window.display();
}

void drawPauseScreen(sf::RenderWindow& window)
{
    drawGameplayBackground(window);
    drawHud(window);
    drawBoard(window);

    sf::RectangleShape overlay;
    overlay.setSize({WINDOW_WIDTH * 1.f, WINDOW_HEIGHT * 1.f});
    overlay.setFillColor(sf::Color(12, 10, 31, 222));
    window.draw(overlay);

    drawPanel(window, 105.f, 110.f, 390.f, 450.f,
              sf::Color(32, 27, 73, 250), sf::Color(169, 139, 238));
    drawText(window, "PAUSED", 218.f, 137.f, 38, sf::Color(255, 220, 145));

    sf::RectangleShape divider;
    divider.setSize({300.f, 2.f});
    divider.setPosition({150.f, 186.f});
    divider.setFillColor(sf::Color(210, 180, 255, 150));
    window.draw(divider);

    drawText(window, "The kingdom is taking a breather", 164.f, 198.f, 15,
             sf::Color(205, 200, 235));
    drawButton(window, "Resume", PAUSE_BUTTON_X, PAUSE_FIRST_BUTTON_Y,
               pauseSelection == 0);
    drawButton(window, "Restart", PAUSE_BUTTON_X,
               PAUSE_FIRST_BUTTON_Y + PAUSE_BUTTON_GAP, pauseSelection == 1);
    drawButton(window, "Main Menu", PAUSE_BUTTON_X,
               PAUSE_FIRST_BUTTON_Y + 2.f * PAUSE_BUTTON_GAP, pauseSelection == 2);
    drawText(window, "P or Escape = Resume", 190.f, 450.f, 15,
             sf::Color(210, 215, 240));
    drawText(window, "F11 = Fullscreen / Windowed", 190.f, 478.f, 15,
             sf::Color(210, 215, 240));

    window.display();
}

void drawErrorScreen(sf::RenderWindow& window)
{
    window.clear(sf::Color(35, 20, 35));

    sf::RectangleShape panel;
    panel.setSize({520.f, 260.f});
    panel.setPosition({40.f, 190.f});
    panel.setFillColor(sf::Color(105, 35, 55));
    panel.setOutlineThickness(4.f);
    panel.setOutlineColor(sf::Color(240, 100, 115));
    window.draw(panel);

    // The window title also reports the exact error without requiring an asset font.
    window.setTitle("Candy Crush - ERROR: " + levelError);
    window.display();
}

void drawResultScreen(sf::RenderWindow& window)
{
    bool playerWon = gameState == GameState::WIN;
    window.clear(playerWon ? sf::Color(23, 48, 67) : sf::Color(48, 22, 55));

    sf::CircleShape glow(240.f);
    glow.setPosition(playerWon ? sf::Vector2f({-100.f, -80.f})
                               : sf::Vector2f({360.f, 420.f}));
    glow.setFillColor(playerWon ? sf::Color(51, 150, 128, 80)
                                : sf::Color(145, 45, 87, 80));
    window.draw(glow);
    if (playerWon)
    {
        drawSparkle(window, 85.f, 125.f, 12.f, sf::Color(255, 228, 145, 220));
        drawSparkle(window, 520.f, 155.f, 10.f, sf::Color(190, 245, 220, 210));
        drawSparkle(window, 105.f, 585.f, 9.f, sf::Color(210, 220, 255, 180));
        drawSparkle(window, 515.f, 575.f, 12.f, sf::Color(255, 210, 150, 200));
    }

    drawPanel(window, 40.f, 150.f, 520.f, 480.f,
              playerWon ? sf::Color(35, 91, 83, 245) : sf::Color(83, 34, 67, 245),
              playerWon ? sf::Color(125, 245, 190) : sf::Color(245, 125, 170));

    drawText(window,
             playerWon ? "YOU WIN!" : "GAME OVER",
             190.f, 190.f, 36,
             playerWon ? sf::Color(220, 255, 225) : sf::Color(255, 225, 230));
    drawText(window, playerWon ? "The candy kingdom celebrates!"
                               : "Every move has been used.",
             150.f, 245.f, 17, sf::Color(235, 225, 245));
    drawText(window, "PLAYER  " + playerName, 190.f, 295.f, 19, sf::Color::White);
    drawText(window, "FINAL SCORE  " + to_string(score), 190.f, 335.f, 22,
             sf::Color(255, 220, 120));
    drawText(window, "TARGET  " + to_string(targetScore), 190.f, 375.f, 18,
             sf::Color(180, 225, 255));
    drawText(window, "TIME  " + formatTime(elapsedSeconds), 190.f, 410.f, 18,
             sf::Color(175, 240, 200));
    drawButton(window, "Restart", 170.f, 445.f, resultSelection == 0);
    drawButton(window, "Main Menu", 170.f, 515.f, resultSelection == 1);

    window.display();
}

void goToMenu()
{
    stopCelebrationAudio();
    gameState = GameState::MENU;
    selectedRow = -1;
    selectedColumn = -1;
    hoveredRow = -1;
    hoveredColumn = -1;
    menuSelection = 0;
}

void showLeaderboard()
{
    leaderboardMessage.clear();
    if (!loadLeaderboard(leaderboardEntries))
        leaderboardMessage = "Leaderboard file was invalid; showing no results.";
    gameState = GameState::LEADERBOARD;
}

void saveAndGoToMenu()
{
    if (saveGame())
    {
        menuMessage = "Game saved. Choose Continue to resume.";
    }
    else
    {
        menuMessage = "Could not save the game.";
        menuSelection = 0;
    }

    goToMenu();

    if (!menuMessage.empty() && menuMessage.find("saved") != string::npos)
        menuSelection = 1;
}

void chooseMenuItem()
{
    if (menuSelection == 0)
        startNewGame();
    else if (menuSelection == 1)
        continueGame();
    else if (menuSelection == 2)
        showLeaderboard();
    else
        menuMessage = "Exit selected. Close the window to quit.";
}

void handleMenuKey(sf::Keyboard::Key key, sf::RenderWindow& window)
{
    if (key == sf::Keyboard::Key::Up)
        menuSelection = (menuSelection + 3) % 4;
    else if (key == sf::Keyboard::Key::Down)
        menuSelection = (menuSelection + 1) % 4;
    else if (key == sf::Keyboard::Key::Enter)
    {
        if (menuSelection == 3)
            window.close();
        else
            chooseMenuItem();
    }
}

void handleNameEntryKey(sf::Keyboard::Key key)
{
    if (key == sf::Keyboard::Key::Enter)
        beginNamedGame();
    else if (key == sf::Keyboard::Key::Escape)
        goToMenu();
}

void handleLeaderboardKey(sf::Keyboard::Key key)
{
    if (key == sf::Keyboard::Key::Escape || key == sf::Keyboard::Key::Enter ||
        key == sf::Keyboard::Key::M)
        goToMenu();
}

void handlePauseKey(sf::Keyboard::Key key)
{
    if (key == sf::Keyboard::Key::Escape || key == sf::Keyboard::Key::P)
    {
        gameState = GameState::PLAYING;
        return;
    }

    if (key == sf::Keyboard::Key::Up)
        pauseSelection = (pauseSelection + 2) % 3;
    else if (key == sf::Keyboard::Key::Down)
        pauseSelection = (pauseSelection + 1) % 3;
    else if (key == sf::Keyboard::Key::Enter)
    {
        if (pauseSelection == 0)
            gameState = GameState::PLAYING;
        else if (pauseSelection == 1)
            restartGame();
        else
            goToMenu();
    }
}

void handleResultKey(sf::Keyboard::Key key)
{
    if (key == sf::Keyboard::Key::Up)
        resultSelection = (resultSelection + 1) % 2;
    else if (key == sf::Keyboard::Key::Down)
        resultSelection = (resultSelection + 1) % 2;
    else if (key == sf::Keyboard::Key::R)
        restartGame();
    else if (key == sf::Keyboard::Key::M || key == sf::Keyboard::Key::Escape)
        goToMenu();
    else if (key == sf::Keyboard::Key::Enter)
    {
        if (resultSelection == 0)
            restartGame();
        else
            goToMenu();
    }
}

void handleMenuClick(sf::Vector2f position, sf::RenderWindow& window)
{
    for (int item = 0; item < 4; item++)
    {
        float y = 205.f + item * 70.f;
        if (pointInside(170.f, y, 260.f, 52.f, position))
        {
            menuSelection = item;
            if (item == 3)
                window.close();
            else
                chooseMenuItem();
            return;
        }
    }
}

void handleLeaderboardClick(sf::Vector2f position)
{
    if (pointInside(170.f, 610.f, 260.f, 52.f, position))
        goToMenu();
}

void handlePauseClick(sf::Vector2f position)
{
    for (int item = 0; item < 3; item++)
    {
        float y = PAUSE_FIRST_BUTTON_Y + item * PAUSE_BUTTON_GAP;
        if (pointInside(170.f, y, 260.f, 52.f, position))
        {
            pauseSelection = item;
            if (item == 0)
                gameState = GameState::PLAYING;
            else if (item == 1)
                restartGame();
            else
                goToMenu();
            return;
        }
    }
}

void handleResultClick(sf::Vector2f position)
{
    for (int item = 0; item < 2; item++)
    {
        float y = 445.f + item * 70.f;
        if (pointInside(170.f, y, 260.f, 52.f, position))
        {
            resultSelection = item;
            if (item == 0)
                restartGame();
            else
                goToMenu();
            return;
        }
    }
}

void handleInput(sf::RenderWindow& window)
{
    while (const optional event = window.pollEvent())
    {
        if (event->is<sf::Event::Closed>())
        {
            // Closing the window is an intentional suspend of an unfinished
            // round.  Do not save while a swap/cascade is mid-animation,
            // because its logical board is temporarily between stable states.
            if ((gameState == GameState::PLAYING ||
                 gameState == GameState::PAUSED) && !animationActive)
            {
                if (!saveGame())
                    cerr << "Could not autosave before closing.\n";
            }
            window.close();
            continue;
        }

        const sf::Event::Resized* resized =
            event->getIf<sf::Event::Resized>();
        if (resized)
        {
            if (!fullscreen)
                windowedSize = resized->size;
            applyLetterboxView(window);
        }

        const sf::Event::KeyPressed* keyPressed =
            event->getIf<sf::Event::KeyPressed>();

        if (keyPressed)
        {
            if (keyPressed->code == sf::Keyboard::Key::F11)
            {
                toggleFullscreen(window);
                continue;
            }

            if (gameState == GameState::MENU)
                handleMenuKey(keyPressed->code, window);
            else if (gameState == GameState::NAME_ENTRY)
                handleNameEntryKey(keyPressed->code);
            else if (gameState == GameState::LEADERBOARD)
                handleLeaderboardKey(keyPressed->code);
            else if (gameState == GameState::PAUSED)
                handlePauseKey(keyPressed->code);
            else if (gameState == GameState::WIN ||
                     gameState == GameState::GAME_OVER)
                handleResultKey(keyPressed->code);
            else if (gameState == GameState::PLAYING)
            {
                if (animationActive)
                    continue;

                if (keyPressed->code == sf::Keyboard::Key::P)
                    gameState = GameState::PAUSED;
                else if (keyPressed->code == sf::Keyboard::Key::M)
                {
                    setAudioMuted(!audioMuted);
                    gameplayMessage = audioMuted ? "Sound muted." : "Sound enabled.";
                    gameplayMessageTime = 1.5f;
                }
                else if (keyPressed->code == sf::Keyboard::Key::Escape)
                    saveAndGoToMenu();
            }
        }

        const sf::Event::TextEntered* textEntered =
            event->getIf<sf::Event::TextEntered>();
        if (textEntered && gameState == GameState::NAME_ENTRY)
        {
            if (textEntered->unicode == 8)
            {
                if (!nameInput.empty())
                    nameInput.pop_back();
            }
            else if (textEntered->unicode >= 32 &&
                     textEntered->unicode <= 126 && nameInput.size() < 12)
            {
                nameInput += static_cast<char>(textEntered->unicode);
            }
        }

        const sf::Event::MouseMoved* moved =
            event->getIf<sf::Event::MouseMoved>();
        if (moved)
        {
            sf::Vector2f position = window.mapPixelToCoords(moved->position);

            if (gameState == GameState::MENU)
            {
                for (int item = 0; item < 4; item++)
                {
                    if (pointInside(170.f, 205.f + item * 70.f,
                                    260.f, 52.f, position))
                        menuSelection = item;
                }
            }
            else if (gameState == GameState::LEADERBOARD)
            {
                if (pointInside(170.f, 610.f, 260.f, 52.f, position))
                    leaderboardMessage = "Click Back or press Escape.";
            }
            else if (gameState == GameState::PAUSED)
            {
                for (int item = 0; item < 3; item++)
                {
                    if (pointInside(PAUSE_BUTTON_X,
                                    PAUSE_FIRST_BUTTON_Y + item * PAUSE_BUTTON_GAP,
                                    260.f, 52.f, position))
                        pauseSelection = item;
                }
            }
            else if (gameState == GameState::WIN ||
                     gameState == GameState::GAME_OVER)
            {
                for (int item = 0; item < 2; item++)
                {
                    if (pointInside(170.f, 445.f + item * 70.f,
                                    260.f, 52.f, position))
                        resultSelection = item;
                }
            }
            else if (gameState == GameState::PLAYING)
            {
                hoveredColumn = static_cast<int>((position.x - BOARD_X) / CELL_SIZE);
                hoveredRow = static_cast<int>((position.y - BOARD_Y) / CELL_SIZE);
                if (hoveredRow < 0 || hoveredRow >= BOARD_SIZE ||
                    hoveredColumn < 0 || hoveredColumn >= BOARD_SIZE)
                {
                    hoveredRow = -1;
                    hoveredColumn = -1;
                }
            }
        }

        const sf::Event::MouseButtonPressed* mouse =
            event->getIf<sf::Event::MouseButtonPressed>();

        if (mouse && mouse->button == sf::Mouse::Button::Left)
        {
            sf::Vector2f position = window.mapPixelToCoords(mouse->position);

            if (gameState == GameState::MENU)
                handleMenuClick(position, window);
            else if (gameState == GameState::LEADERBOARD)
                handleLeaderboardClick(position);
            else if (gameState == GameState::PAUSED)
                handlePauseClick(position);
            else if (gameState == GameState::WIN ||
                     gameState == GameState::GAME_OVER)
                handleResultClick(position);
            else if (gameState == GameState::PLAYING)
            {
                int column = static_cast<int>((position.x - BOARD_X) / CELL_SIZE);
                int row = static_cast<int>((position.y - BOARD_Y) / CELL_SIZE);

                if (row >= 0 && row < BOARD_SIZE &&
                    column >= 0 && column < BOARD_SIZE)
                    handleBoardClick(row, column);
            }
        }
    }
}

void updateGame(float deltaTime)
{
    visualTime += deltaTime;
    updateAudio();
    updateCandyParticles(deltaTime);

    if (gameState == GameState::PLAYING)
    {
        elapsedTimer += deltaTime;
        while (elapsedTimer >= 1.f)
        {
            elapsedSeconds++;
            elapsedTimer -= 1.f;
        }

        if (gameplayMessageTime > 0.f)
        {
            gameplayMessageTime -= deltaTime;
            if (gameplayMessageTime <= 0.f)
                gameplayMessage.clear();
        }
    }
    updateAnimation(deltaTime);
}

void drawGame(sf::RenderWindow& window)
{
    if (gameState == GameState::MENU)
    {
        drawMenu(window);
        return;
    }

    if (gameState == GameState::NAME_ENTRY)
    {
        drawNameEntry(window);
        return;
    }

    if (gameState == GameState::LEADERBOARD)
    {
        drawLeaderboard(window);
        return;
    }

    if (gameState == GameState::ERROR)
    {
        drawErrorScreen(window);
        return;
    }

    if (gameState == GameState::WIN || gameState == GameState::GAME_OVER)
    {
        drawResultScreen(window);
        return;
    }

    if (gameState == GameState::PAUSED)
    {
        drawPauseScreen(window);
        return;
    }

    drawGameplayBackground(window);
    drawHud(window);
    drawBoard(window);
    drawGameplayMessage(window);
    window.display();
}

int main()
{
    candyParticles.reserve(320);
    loadFont();
    loadAudio();

    if (!verifyInvalidVoiceSequence())
    {
        cerr << "Invalid voice sequence self-check failed.\n";
        return 1;
    }

    if (!verifyRecordComparison())
    {
        cerr << "Leaderboard record comparison self-check failed.\n";
        return 1;
    }

    if (!verifyLeaderboardOrdering())
    {
        cerr << "Leaderboard ordering self-check failed.\n";
        return 1;
    }

    if (!loadCandyTextures())
    {
        levelError = candyTextureError;
        gameState = GameState::ERROR;
    }
    else if (!loadLevel("level.txt"))
        gameState = GameState::ERROR;

    sf::RenderWindow window(sf::VideoMode({WINDOW_WIDTH, WINDOW_HEIGHT}),
                            "Candy Crush");
    window.setFramerateLimit(60);
    applyLetterboxView(window);
    sf::Clock frameClock;

    while (window.isOpen())
    {
        handleInput(window);

        if (gameState != GameState::ERROR)
        {
            float deltaTime = min(0.05f, frameClock.restart().asSeconds());
            updateGame(deltaTime);
        }

        drawGame(window);
    }

    return 0;
}
