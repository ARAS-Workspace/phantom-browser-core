# Copyright 2012 The Chromium Authors
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

'''Handling of the <message> element.'''

import os
import re

from grit.node import base

from grit import clique
from grit import exception
from grit import tclib
from grit import util


# Matches exactly three dots ending a line or followed by whitespace.
_ELLIPSIS_PATTERN = re.compile(r'(?<!\.)\.\.\.(?=$|\s)')
_ELLIPSIS_SYMBOL = '\u2026'  # Ellipsis

# Phantom: messages from these branding string files, and the messages
# named below from other string files, carry the Phantom Browser name in
# place of Chromium, in the source text and in every translation.
_PHANTOM_BRAND_FILES = frozenset((
  'chromium_strings.grd',
  'components_chromium_strings.grd',
  'extensions_chromium_strings.grdp',
  'settings_chromium_strings.grdp',
))
_PHANTOM_BRAND_MESSAGES = frozenset((
  'IDS_AUTOFILL_DELETE_AUTOCOMPLETE_SUGGESTION_CONFIRMATION_BODY',
  'IDS_AUTOFILL_DELETE_CREDIT_CARD_SUGGESTION_CONFIRMATION_BODY',
  'IDS_AUTOFILL_DELETE_PROFILE_SUGGESTION_CONFIRMATION_BODY',
  'IDS_AUTOFILL_SAVE_AND_FILL_DIALOG_EXPLANATION_LOCAL',
  'IDS_AUTOFILL_SAVE_AND_FILL_DIALOG_EXPLANATION_UPLOAD',
  'IDS_AUTOFILL_SAVE_AND_FILL_TO_WALLET_DIALOG_EXPLANATION_UPLOAD',
  'IDS_CERT_ERROR_AUTHORITY_INVALID_DETAILS_V2',
  'IDS_CLOCK_ERROR_EXPLANATION',
  'IDS_KNOWN_INTERCEPTION_BODY2',
  'IDS_NEW_TAB_OTR_NOT_SAVED',
  'IDS_PRIVACY_GUIDE_COOKIE_SETTINGS_ALLOW_THINGS_TO_CONSIDER_BULLET_TWO',
  'IDS_SAD_TAB_RELOAD_RESTART_BROWSER',
  'IDS_SEARCH_ENGINE_CHOICE_INFO_DIALOG_BODY_FIRST_PARAGRAPH',
  'IDS_SEARCH_ENGINE_CHOICE_INFO_DIALOG_BODY_SECOND_PARAGRAPH',
  'IDS_SEARCH_ENGINE_CHOICE_INFO_DIALOG_BODY_THIRD_PARAGRAPH',
  'IDS_SEARCH_ENGINE_CHOICE_INFO_DIALOG_BODY_THIRD_PARAGRAPH_INSTRUCTIVE',
  'IDS_SEARCH_ENGINE_CHOICE_INFO_DIALOG_TITLE',
  'IDS_SEARCH_ENGINE_CHOICE_PAGE_SUBTITLE_INFO_LINK_A11Y_LABEL',
  'IDS_SETTINGS_AUTOFILL_AI_TOGGLE_SUB_LABEL',
  'IDS_SETTINGS_AUTOFILL_AI_TOGGLE_SUB_LABEL_V2',
  'IDS_SETTINGS_AUTOFILL_AI_WHEN_ON_CAN_FILL_DIFFICULT_FIELDS',
  'IDS_SETTINGS_COOKIES_BLOCK_THIRD_PARTY_SETTINGS_ALLOW_BULLET_THREE',
  'IDS_SSL_NONOVERRIDABLE_INVALID',
  'IDS_SSL_NONOVERRIDABLE_MORE',
))
_PHANTOM_BRAND_PATTERN = re.compile(r'(?<![A-Za-z])Chromium(?!\s?OS)')
_PHANTOM_BRAND_NAME = 'Phantom Browser'

# Phantom: messages that name this browser Chrome carry the Phantom Browser name
# too, also where only a translation has the name. A message with another name
# that has Chrome in it keeps its text, and so do the words in lowercase that the
# address bar looks for.
_PHANTOM_CHROME_PATTERN = re.compile(
  r'(?:Google\s)?Chrome(?![A-Z]|book|cast|\s?OS)'
)
_PHANTOM_CHROME_OTHER_NAMES = re.compile(
  r'Chrome (?:Apps?\b|Enterprise|Labs|Memory|Browser Cloud|for (?:iOS|Testing))'
  r'|(?:Google|Download) Chrome|\bStore\b|\bDevTools\b'
)
# The name before the word browser, which it has in it.
_PHANTOM_NAME_TWICE = re.compile(
  _PHANTOM_BRAND_NAME + r'[\s-][Bb]rowser(?![a-z]{4})'
)
# The ends that Chrome and Chromium have in the languages where an end goes with
# the sound of the name, and the ends of the new name.
_PHANTOM_NAME_ENDS = {
  'hu': {
    'ot': 't',
    'ban': 'ben',
    'ba': 'be',
    'b\u00f3l': 'b\u0151l',
    'nak': 'nek',
    'ra': 're',
    'r\u00f3l': 'r\u0151l',
    't\u00f3l': 't\u0151l',
    'hoz': 'hez',
    'mal': 'rel',
  },
  'ko': {
    '\uc744': '\ub97c',
    '\uc774': '\uac00',
    '\uc774\ub098': '\ub098',
    '\uc740': '\ub294',
    '\uc73c\ub85c': '\ub85c',
  },
  'tr': {
    'u': '\u0131',
    'un': '\u0131n',
    'unuz': '\u0131n\u0131z',
    'unuzu': '\u0131n\u0131z\u0131',
  },
}
# The forms of the two names in the languages that change more than the end.
_PHANTOM_CHROME_FORMS = {
  'cs': ((r'Chromu\b', 'Phantom Browseru'),),
  'fi': (
    (r'Chromeen\b', 'Phantom Browseriin'),
    (r'Chrome(?=(?:n|a|ssa|sta|lla|lta|lle|ksi)\b)', 'Phantom Browseri'),
  ),
  'sk': (
    (r'Chromom\b', 'Phantom Browserom'),
    (r'Chromu\b', 'Phantom Browseru'),
  ),
  'sl': (
    (r'Chromov', 'Phantom Browserjev'),
    (r'Chrom([au])\b', r'Phantom Browserj\1'),
  ),
}
_PHANTOM_CHROMIUM_FORMS = {
  'sl': (
    (r'Chromiumov', 'Phantom Browserjev'),
    (r'Chromiumom\b', 'Phantom Browserjem'),
    (r'Chromium([au])\b', r'Phantom Browserj\1'),
  ),
}


def _ReplaceName(text, lang, name, pattern, forms):
  '''Returns `text` with the Phantom Browser name in place of `name`.'''
  for form, new_form in forms.get(lang, ()):
    text = re.sub(form, new_form, text)
  if ends := _PHANTOM_NAME_ENDS.get(lang):
    text = re.sub(
      rf"{name}(?:-|(['\u2019]?))({'|'.join(ends)})(?!\w)",
      lambda m: _PHANTOM_BRAND_NAME + (m[1] or '') + ends[m[2]],
      text,
    )
  return pattern.sub(_PHANTOM_BRAND_NAME, text)


def _NamesThisBrowserChrome(source_text, text):
  '''Returns whether `text` has Chrome as the name of this browser.
  `source_text` is the same message in English.'''
  if 'Chrom' not in text or _PHANTOM_CHROME_OTHER_NAMES.search(source_text):
    return False
  return ('chrome' not in source_text.lower() or
          bool(_PHANTOM_CHROME_PATTERN.search(source_text)))


def _UsePhantomName(source_text, text, lang, is_brand_message):
  '''Returns `text`, a message in the language `lang`, with the name of this
  browser. Chromium is that name in a brand message only.'''
  if is_brand_message:
    text = _ReplaceName(text, lang, 'Chromium', _PHANTOM_BRAND_PATTERN,
                        _PHANTOM_CHROMIUM_FORMS)
  if _NamesThisBrowserChrome(source_text, text):
    text = _ReplaceName(text, lang, 'Chrome', _PHANTOM_CHROME_PATTERN,
                        _PHANTOM_CHROME_FORMS)
  return _PHANTOM_NAME_TWICE.sub(_PHANTOM_BRAND_NAME, text)

# Finds whitespace at the start and end of a string which can be multiline.
_WHITESPACE = re.compile(
  r'(?P<start>\s*)(?P<body>.+?)(?P<end>\s*)\Z', re.DOTALL | re.MULTILINE
)

# <ph> placeholder elements should contain the special character formatters
# used to format <ph> element content.
# Android format.
_ANDROID_FORMAT = (
  r'%[1-9]+\$'
  r'([-#+ 0,(]*)([0-9]+)?(\.[0-9]+)?'
  r'([bBhHsScCdoxXeEfgGaAtT%n])'
)
# Chrome l10n format.
_CHROME_FORMAT = r'\$+\d'
# Windows EWT numeric and GRIT %s %d formats.
_OTHER_FORMAT = r'%[0-9sd]'

# Finds formatters that must be in a placeholder (<ph>) element.
_FORMATTERS = re.compile(
  '(%s)|(%s)|(%s)' % (_ANDROID_FORMAT, _CHROME_FORMAT, _OTHER_FORMAT)
)
_BAD_PLACEHOLDER_MSG = (
  'ERROR: Placeholder formatter found outside of <ph> '
  'tag in message "%s" in %s.'
)
_INVALID_PH_CHAR_MSG = (
  'ERROR: Invalid format characters found in message "%s" <ph> tag in %s.'
)

# Finds HTML tag tokens.
_HTMLTOKEN = re.compile(r'<[/]?[a-z][a-z0-9]*[^>]*>', re.I)

# Finds HTML entities.
_HTMLENTITY = re.compile(r'&[^\s]*;')


class MessageNode(base.ContentNode):
  '''A <message> element.'''

  # For splitting a list of things that can be separated by commas or
  # whitespace
  _SPLIT_RE = re.compile(r'\s*,\s*|\s+')

  def __init__(self):
    super().__init__()
    # Valid after EndParsing, this is the MessageClique that contains the
    # source message and any translations of it that have been loaded.
    self.clique = None

    # We don't send leading and trailing whitespace into the translation
    # console, but rather tack it onto the source message and any
    # translations when formatting them into RC files or what have you.
    self.ws_at_start = ''  # Any whitespace characters at the start of the text
    self.ws_at_end = ''  # --"-- at the end of the text

    # A list of "shortcut groups" this message is in.  We check to make sure
    # that shortcut keys (e.g. &J) within each shortcut group are unique.
    self.shortcut_groups_ = []

    # Formatter-specific data used to control the output of individual strings.
    # formatter_data is a space separated list of C preprocessor-style
    # definitions. Names without values are given the empty string value.
    # Example: "foo=5 bar baz=100"
    self.formatter_data = {}

    # Whether or not to convert ... -> U+2026 within Translate().
    self._replace_ellipsis = False

  def _IsValidChild(self, child):
    return isinstance(child, (PhNode))

  def _IsValidAttribute(self, name, value):
    if name not in [
      'name',
      'offset',
      'translateable',
      'desc',
      'meaning',
      'internal_comment',
      'shortcut_groups',
      'custom_type',
      'validation_expr',
      'use_name_for_id',
      'sub_variable',
      'formatter_data',
      'is_accessibility_with_no_ui',
    ]:
      return False
    if name in ('translateable', 'sub_variable') and value not in [
      'true',
      'false',
    ]:
      return False
    return True

  def SetReplaceEllipsis(self, value):
    r'''Sets whether to replace ... with \u2026.'''
    self._replace_ellipsis = value

  def MandatoryAttributes(self):
    return ['name|offset']

  def DefaultAttributes(self):
    return {
      'custom_type': '',
      'desc': '',
      'formatter_data': '',
      'internal_comment': '',
      'is_accessibility_with_no_ui': 'false',
      'meaning': '',
      'shortcut_groups': '',
      'sub_variable': 'false',
      'translateable': 'true',
      'use_name_for_id': 'false',
      'validation_expr': '',
    }

  def HandleAttribute(self, attrib, value):
    base.ContentNode.HandleAttribute(self, attrib, value)
    if attrib != 'formatter_data':
      return

    # Parse value, a space-separated list of defines, into a dict.
    # Example: "foo=5 bar" -> {'foo':'5', 'bar':''}
    for item in value.split():
      name, _, val = item.partition('=')
      self.formatter_data[name] = val

  def GetTextualIds(self):
    '''
    Returns the concatenation of the parent's node first_id and
    this node's offset if it has one, otherwise just call the
    superclass' implementation
    '''
    if 'offset' not in self.attrs:
      return super().GetTextualIds()

    # we search for the first grouping node in the parents' list
    # to take care of the case where the first parent is an <if> node
    grouping_parent = self.parent
    import grit.node.empty

    while grouping_parent and not isinstance(
      grouping_parent, grit.node.empty.GroupingNode
    ):
      grouping_parent = grouping_parent.parent

    assert 'first_id' in grouping_parent.attrs
    return [grouping_parent.attrs['first_id'] + '_' + self.attrs['offset']]

  def IsTranslateable(self):
    return self.attrs['translateable'] == 'true'

  def EndParsing(self):
    super().EndParsing()

    # Make the text (including placeholder references) and list of placeholders,
    # verify placeholder formats, then strip and store leading and trailing
    # whitespace and create the tclib.Message() and a clique to contain it.

    text = ''
    placeholders = []

    for item in self.mixed_content:
      if isinstance(item, str):
        # Not a <ph> element: fail if any <ph> formatters are detected.
        if _FORMATTERS.search(item):
          print(_BAD_PLACEHOLDER_MSG % (item, self.source))
          raise exception.PlaceholderNotInsidePhNode
        text += item
      else:
        # Extract the <ph> element components.
        presentation = item.attrs['name'].upper()
        text += presentation
        ex = ' '  # <ex> example element cdata if present.
        if len(item.children):
          ex = item.children[0].GetCdata()
        original = item.GetCdata()

        # Sanity check the <ph> element content.
        cdata = original
        # Replace all HTML tag tokens in cdata.
        match = _HTMLTOKEN.search(cdata)
        while match:
          cdata = cdata.replace(match.group(0), '_')
          match = _HTMLTOKEN.search(cdata)
        # Replace all HTML entities in cdata.
        match = _HTMLENTITY.search(cdata)
        while match:
          cdata = cdata.replace(match.group(0), '_')
          match = _HTMLENTITY.search(cdata)
        # Remove first matching formatter from cdata.
        match = _FORMATTERS.search(cdata)
        if match:
          cdata = cdata.replace(match.group(0), '')
        # Fail if <ph> special chars remain in cdata.
        if re.search(r'[%\$]', cdata):
          message_id = self.attrs['name'] + ' ' + original
          print(_INVALID_PH_CHAR_MSG % (message_id, self.source))
          raise exception.InvalidCharactersInsidePhNode

        # Otherwise, accept this <ph> placeholder.
        placeholders.append(tclib.Placeholder(presentation, original, ex))

    m = _WHITESPACE.match(text)
    if m:
      self.ws_at_start = m.group('start')
      self.ws_at_end = m.group('end')
      text = m.group('body')

    self.shortcut_groups_ = self._SPLIT_RE.split(self.attrs['shortcut_groups'])
    self.shortcut_groups_ = [i for i in self.shortcut_groups_ if i != '']

    description_or_id = self.attrs['desc']
    if description_or_id == '' and 'name' in self.attrs:
      description_or_id = 'ID: %s' % self.attrs['name']

    assigned_id = None
    if self.attrs['use_name_for_id'] == 'true':
      assigned_id = self.attrs['name']
    message = tclib.Message(
      text=text,
      placeholders=placeholders,
      description=description_or_id,
      meaning=self.attrs['meaning'],
      assigned_id=assigned_id,
    )
    self.InstallMessage(message)

  def InstallMessage(self, message):
    '''Sets this node's clique from a tclib.Message instance.

    Args:
      message: A tclib.Message.
    '''
    self.clique = self.UberClique().MakeClique(message, self.IsTranslateable())
    for group in self.shortcut_groups_:
      self.clique.AddToShortcutGroup(group)
    if self.attrs['custom_type'] != '':
      self.clique.SetCustomType(
        util.NewClassInstance(self.attrs['custom_type'], clique.CustomType)
      )
    elif self.attrs['validation_expr'] != '':
      self.clique.SetCustomType(
        clique.OneOffCustomType(self.attrs['validation_expr'])
      )

  def SubstituteMessages(self, substituter):
    '''Applies substitution to this message.

    Args:
      substituter: a grit.util.Substituter object.
    '''
    message = substituter.SubstituteMessage(self.clique.GetMessage())
    if message is not self.clique.GetMessage():
      self.InstallMessage(message)

  def GetCliques(self):
    return [self.clique] if self.clique else []

  def Translate(self, lang, gender):
    '''Returns a translated version of this message.'''
    assert self.clique
    msg = self.clique.MessageForLanguageAndGender(
      lang, gender, self.PseudoIsAllowed(), self.ShouldFallbackToEnglish()
    ).GetRealContent()
    # Optimization: Avoid the overhead of regular expression substitution if the
    # string clearly does not contain the target '...'.
    if self._replace_ellipsis and '...' in msg:
      msg = _ELLIPSIS_PATTERN.sub(_ELLIPSIS_SYMBOL, msg)
    # Always remove all byte order marks (\uFEFF) https://crbug.com/1033305
    msg = msg.replace('\ufeff', '')
    source = os.path.basename(getattr(self, 'source', None) or '')
    msg = _UsePhantomName(
      self.clique.GetMessage().GetRealContent(), msg, lang,
      source in _PHANTOM_BRAND_FILES or
      self.attrs.get('name') in _PHANTOM_BRAND_MESSAGES)
    return msg.replace('[GRITLANGCODE]', lang)

  def NameOrOffset(self):
    key = 'name' if 'name' in self.attrs else 'offset'
    return self.attrs[key]

  def ExpandVariables(self):
    '''We always expand variables on Messages.'''
    return True

  def GetDataPackValue(self, lang, gender, encoding):
    '''Returns a str represenation for a data_pack entry.'''
    message = self.ws_at_start + self.Translate(lang, gender) + self.ws_at_end
    return util.Encode(message, encoding)

  def IsResourceMapSource(self):
    return True

  @staticmethod
  def Construct(parent, message, name, desc='', meaning='', translateable=True):
    '''Constructs a new message node that is a child of 'parent', with the
    name, desc, meaning and translateable attributes set using the same-named
    parameters and the text of the message and any placeholders taken from
    'message', which must be a tclib.Message() object.'''
    # Convert type to appropriate string
    translateable = 'true' if translateable else 'false'

    node = MessageNode()
    node.StartParsing('message', parent)
    node.HandleAttribute('name', name)
    node.HandleAttribute('desc', desc)
    node.HandleAttribute('meaning', meaning)
    node.HandleAttribute('translateable', translateable)

    items = message.GetContent()
    for ix, item in enumerate(items):
      if isinstance(item, str):
        # Ensure whitespace at front and back of message is correctly handled.
        if ix == 0:
          item = "'''" + item
        if ix == len(items) - 1:
          item = item + "'''"

        node.AppendContent(item)
      else:
        phnode = PhNode()
        phnode.StartParsing('ph', node)
        phnode.HandleAttribute('name', item.GetPresentation())
        phnode.AppendContent(item.GetOriginal())

        if len(item.GetExample()) and item.GetExample() != ' ':
          exnode = ExNode()
          exnode.StartParsing('ex', phnode)
          exnode.AppendContent(item.GetExample())
          exnode.EndParsing()
          phnode.AddChild(exnode)

        phnode.EndParsing()
        node.AddChild(phnode)

    node.EndParsing()
    return node


class PhNode(base.ContentNode):
  '''A <ph> element.'''

  def _IsValidChild(self, child):
    return isinstance(child, ExNode)

  def MandatoryAttributes(self):
    return ['name']

  def EndParsing(self):
    super().EndParsing()
    # We only allow a single example for each placeholder
    if len(self.children) > 1:
      raise exception.TooManyExamples()

  def GetTextualIds(self):
    # The 'name' attribute is not an ID.
    return []


class ExNode(base.ContentNode):
  '''An <ex> element.'''

  pass
