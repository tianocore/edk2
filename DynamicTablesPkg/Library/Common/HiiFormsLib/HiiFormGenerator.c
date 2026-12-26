/** @file
  Dynamic Hii Form Generation API functions

  Copyright (c) 2026, Arm Limited. All rights reserved.<BR>

  SPDX-License-Identifier: BSD-2-Clause-Patent

  @par Reference(s):
  - UEFI specification 2.11, section 33.3.8 Forms Package

**/

#include <Base.h>
#include <Guid/MdeModuleHii.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HiiLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Uefi/UefiInternalFormRepresentation.h>

#include "InternalHiiFormsLib.h"

// Forward declaration of the condition node freeing up
// function
static
VOID
DynHiiFreeCondition (
  IN DYN_HII_CONDITION  *Condition
  );

/** Check if the varstore ID has already been added.

  Check if the variable store ID has already been added as
  part of an earlier added variable store.

  @param [in]  VarstoreList     List of added variable stores.
  @param [in]  VarstoreId       Variable store ID to look for
                                in the list.

  @retval EFI_SUCCESS             If a duplicate variable store ID
                                  is not found.
  @retval EFI_ALREADY_STARTED     A duplicate variable store ID found.
  @retval EFI_INVALID_PARAMETER   Node type is not DynHiiNodeVarstore.

**/
static
EFI_STATUS
DynHiiVarstoreIdCheck (
  IN  CONST LIST_ENTRY       *VarstoreList,
  IN        EFI_VARSTORE_ID  VarstoreId
  )
{
  LIST_ENTRY        *Link;
  EFI_VARSTORE_ID   Id;
  DYN_HII_NODE_HDR  *Hdr;
  DYN_HII_VARSTORE  *Varstore;

  ASSERT (VarstoreList != NULL);
  ASSERT (VarstoreId != 0);

  Link = GetFirstNode (VarstoreList);
  while (!IsNull (VarstoreList, Link)) {
    Hdr = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    if (Hdr->Type != DynHiiNodeVarstore) {
      ASSERT (Hdr->Type == DynHiiNodeVarstore);
      return EFI_INVALID_PARAMETER;
    }

    Varstore = (DYN_HII_VARSTORE *)Hdr;
    switch (Varstore->VarstoreType) {
      case DynHiiVarstoreBuffer:
        Id = Varstore->Data.Buffer.VarstoreId;
        break;

      case DynHiiVarstoreEfi:
        Id = Varstore->Data.Efi.VarstoreId;
        break;

      case DynHiiVarstoreNameValue:
        Id = Varstore->Data.NameValue.VarstoreId;
        break;

      default:
        ASSERT (0);
        return EFI_INVALID_PARAMETER;
    }

    if (Id == VarstoreId) {
      return EFI_ALREADY_STARTED;
    }

    Link = GetNextNode (VarstoreList, Link);
  }

  return EFI_SUCCESS;
}

/** Free up the question ID buffer.

  Free up the memory allocated for the sorted question ID
  buffer.

  @param [in]   QuestionIdArr   Pointer to a structure holding
                                the sorted question ID array.

**/
static
VOID
DynHiiFreeQuestionIdBuf (
  IN  DYN_HII_QUESTION_ID_BUF  *QuestionIdArr
  )
{
  if (QuestionIdArr == NULL) {
    return;
  }

  if (QuestionIdArr->Ids != NULL) {
    FreePool (QuestionIdArr->Ids);
  }
}

/** Initialize the question ID buffer.

  Allocate memory store question ID's and initialize the corresponding
  members of the question ID buffer structure.

  @param [in, out]  QuestionIdArr   Pointer to a structure holding the
                                    sorted question ID array.

  @retval EFI_SUCCESS             Question ID buffer allocated.
  @retval EFI_INVALID_PARAMETER   One of the input parameters is invalid.
  @retval EFI_OUT_OF_RESOURCES    Unable to allocate resources.

**/
static
EFI_STATUS
DynHiiQuestionIdBufInit (
  IN OUT DYN_HII_QUESTION_ID_BUF  *QuestionIdArr
  )
{
  UINTN            Capacity;
  EFI_QUESTION_ID  *NewIds;

  if (QuestionIdArr == NULL) {
    ASSERT (QuestionIdArr != NULL);
    return EFI_INVALID_PARAMETER;
  }

  if (QuestionIdArr->Count != 0) {
    ASSERT (QuestionIdArr->Count == 0);
    return EFI_INVALID_PARAMETER;
  }

  if (QuestionIdArr->Capacity != 0) {
    ASSERT (QuestionIdArr->Capacity == 0);
    return EFI_INVALID_PARAMETER;
  }

  if (QuestionIdArr->Ids != NULL) {
    ASSERT (QuestionIdArr->Ids == NULL);
    return EFI_INVALID_PARAMETER;
  }

  Capacity = 8;
  NewIds   = AllocateZeroPool (Capacity * sizeof (EFI_QUESTION_ID));
  if (NewIds == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  QuestionIdArr->Ids      = NewIds;
  QuestionIdArr->Capacity = Capacity;

  return EFI_SUCCESS;
}

/** Check if the question ID has already been added.

  Iterate through the sorted array of question ID's, and check
  if the question ID has already been added. Add the question
  ID to the sorted array if it has not been already added.

  @param [in, out]  QuestionIdArr   Pointer to a structure holding the
                                    sorted question ID array.
  @param [in]       QuestionId      Question ID to look for in the sorted
                                    array.

  @retval EFI_SUCCESS             Question ID not present in the array.
  @retval EFI_ALREADY_STARTED     Question ID is already present in the
                                  array.
  @retval EFI_INVALID_PARAMETER   One of the input parameters is invalid.

**/
static
EFI_STATUS
DynHiiQuestionIdCheck (
  IN OUT DYN_HII_QUESTION_ID_BUF  *QuestionIdArr,
  IN     EFI_QUESTION_ID          QuestionId
  )
{
  UINTN            Low;
  UINTN            High;
  UINTN            Mid;
  UINTN            Insert;
  UINTN            NewCapacity;
  EFI_QUESTION_ID  *NewIds;

  if ((QuestionIdArr == NULL) || (QuestionId == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  Low  = 0;
  High = QuestionIdArr->Count;

  while (Low < High) {
    Mid = Low + ((High - Low) / 2);

    if (QuestionIdArr->Ids[Mid] == QuestionId) {
      return EFI_ALREADY_STARTED;
    }

    if (QuestionIdArr->Ids[Mid] < QuestionId) {
      Low = Mid + 1;
    } else {
      High = Mid;
    }
  }

  ASSERT (Low == High);
  Insert = Low;
  if (QuestionIdArr->Count == QuestionIdArr->Capacity) {
    NewCapacity = QuestionIdArr->Capacity * 2;

    NewIds = ReallocatePool (
               QuestionIdArr->Capacity * sizeof (EFI_QUESTION_ID),
               NewCapacity * sizeof (EFI_QUESTION_ID),
               QuestionIdArr->Ids
               );
    if (NewIds == NULL) {
      return EFI_OUT_OF_RESOURCES;
    }

    QuestionIdArr->Ids      = NewIds;
    QuestionIdArr->Capacity = NewCapacity;
  }

  if (Insert < QuestionIdArr->Count) {
    CopyMem (
      &QuestionIdArr->Ids[Insert + 1],
      &QuestionIdArr->Ids[Insert],
      (QuestionIdArr->Count - Insert) * sizeof (EFI_QUESTION_ID)
      );
  }

  QuestionIdArr->Ids[Insert] = QuestionId;
  QuestionIdArr->Count++;

  return EFI_SUCCESS;
}

/** Get the child list for the parent

  Given the parent type, get the child list from the
  parent.

  @param [in] ParentHandle    Pointer to the parent.

  @retval Pointer to the child list, NULL if parent type
          is not valid.

**/
LIST_ENTRY *
DynHiiGetNodeChildList (
  IN DYN_HII_HANDLE  ParentHandle
  )
{
  DYN_HII_NODE_HDR  *Hdr;

  if (ParentHandle == NULL) {
    return NULL;
  }

  Hdr = (DYN_HII_NODE_HDR *)ParentHandle;

  switch (Hdr->Type) {
    case DynHiiNodeFormset:
      return &((DYN_HII_FORMSET *)ParentHandle)->ChildList;

    case DynHiiNodeForm:
      return &((DYN_HII_FORM *)ParentHandle)->ChildList;

    case DynHiiNodeStatement:
      return &((DYN_HII_STATEMENT *)ParentHandle)->ChildList;

    case DynHiiNodeCondition:
      return &((DYN_HII_CONDITION *)ParentHandle)->ChildList;

    default:
      return NULL;
  }
}

/** Check if this is a question or a statement

  Check if the statement passed is a question, as not all
  statements are questions.

  @param [in]  StatementType    Type of the statement

  @retval TRUE if question, FALSE otherwise

**/
static
BOOLEAN
IsTypeQuestion (
  IN  DYN_HII_STATEMENT_TYPE  StatementType
  )
{
  ASSERT (StatementType != DynHiiStOrderedList);
  ASSERT (StatementType != DynHiiStAction);
  ASSERT (StatementType != DynHiiStString);
  ASSERT (StatementType != DynHiiStText);
  ASSERT (StatementType != DynHiiStPassword);

  switch (StatementType) {
    case DynHiiStSubtitle:
    case DynHiiStText:
      return FALSE;

    default:
      return TRUE;
  }
}

/** Get the parent node of the requested type.

  Walk through the condition parent chain to get the parent node
  of the requested type.

  @param [in]  ParentHandle     Parent under which the node is being
                                added.
  @param [in]  NodeType         Node type to find.

  @retval Pointer to the requested parent node, or NULL if not found.

**/
static
DYN_HII_NODE_HDR *
DynHiiGetConditionAncestorNode (
  IN DYN_HII_HANDLE     ParentHandle,
  IN DYN_HII_NODE_TYPE  NodeType
  )
{
  DYN_HII_NODE_HDR   *Hdr;
  DYN_HII_CONDITION  *Condition;

  ASSERT (ParentHandle != NULL);
  ASSERT (NodeType != 0);

  Hdr = ParentHandle;
  while (Hdr->Type == DynHiiNodeCondition) {
    Condition = (DYN_HII_CONDITION *)Hdr;
    if (Condition->ParentNode == NULL) {
      return NULL;
    }

    Hdr = Condition->ParentNode;
  }

  if (Hdr->Type != NodeType) {
    return NULL;
  }

  return Hdr;
}

/** Check if the parent node is valid.

  For a node that is being added, check if the parent node is
  valid.

  @param [in]  Node             Node that is being added.
  @param [in]  ParentHandle     Parent under which the node is being
                                added.

  @retval TRUE if the parent is valid, FALSE otherwise.

**/
static
BOOLEAN
IsParentValid (
  IN DYN_HII_NODE_TYPE  Node,
  IN DYN_HII_HANDLE     ParentHandle
  )
{
  DYN_HII_NODE_HDR  *Hdr;

  ASSERT (ParentHandle != NULL);
  ASSERT (Node != 0);

  Hdr = ParentHandle;

  switch (Node) {
    case DynHiiNodeForm:
      if ((Hdr->Type != DynHiiNodeFormset) &&
          (Hdr->Type != DynHiiNodeCondition))
      {
        return FALSE;
      }

      if (Hdr->Type == DynHiiNodeCondition) {
        Hdr = DynHiiGetConditionAncestorNode (ParentHandle, DynHiiNodeFormset);
        if (Hdr == NULL) {
          return FALSE;
        }
      }

      break;

    case DynHiiNodeStatement:
      if ((Hdr->Type != DynHiiNodeForm) &&
          (Hdr->Type != DynHiiNodeCondition))
      {
        return FALSE;
      }

      if (Hdr->Type == DynHiiNodeCondition) {
        Hdr = DynHiiGetConditionAncestorNode (ParentHandle, DynHiiNodeForm);
        if (Hdr == NULL) {
          return FALSE;
        }
      }

      break;

    case DynHiiNodeOption:
      if ((Hdr->Type != DynHiiNodeStatement) &&
          (Hdr->Type != DynHiiNodeCondition))
      {
        return FALSE;
      }

      if (Hdr->Type == DynHiiNodeCondition) {
        Hdr = DynHiiGetConditionAncestorNode (
                ParentHandle,
                DynHiiNodeStatement
                );
        if (Hdr == NULL) {
          return FALSE;
        }
      }

      break;

    case DynHiiNodeDefault:
      if ((Hdr->Type != DynHiiNodeStatement) &&
          (Hdr->Type != DynHiiNodeCondition))
      {
        return FALSE;
      }

      if (Hdr->Type == DynHiiNodeCondition) {
        Hdr = DynHiiGetConditionAncestorNode (
                ParentHandle,
                DynHiiNodeStatement
                );
        if (Hdr == NULL) {
          return FALSE;
        }
      }

      break;

    default:
      return FALSE;
  }

  return TRUE;
}

/** Check if the default has already been added.

  Check if the default has already been added for the provided
  DefaultId which corresponds to a default store.

  @param [in]  ChildList        List to check for the Default.
  @param [in]  DefaultId        Default ID to look for in the list.

  @retval TRUE if the default exists, FALSE otherwise

**/
static
BOOLEAN
IsDefaultPresent (
  IN  LIST_ENTRY  *ChildList,
  IN  UINT16      DefaultId
  )
{
  LIST_ENTRY         *Link;
  DYN_HII_NODE_HDR   *Hdr;
  DYN_HII_CONDITION  *Condition;
  DYN_HII_DEFAULT    *Default;

  Link = GetFirstNode (ChildList);
  while (!IsNull (ChildList, Link)) {
    Hdr = BASE_CR (Link, DYN_HII_NODE_HDR, Link);

    if (Hdr->Type == DynHiiNodeCondition) {
      Condition = (DYN_HII_CONDITION *)Hdr;
      if (IsDefaultPresent (&Condition->ChildList, DefaultId)) {
        return TRUE;
      }
    } else if (Hdr->Type == DynHiiNodeDefault) {
      Default = (DYN_HII_DEFAULT *)Hdr;

      if (Default->DefaultId == DefaultId) {
        return TRUE;
      }
    }

    Link = GetNextNode (ChildList, Link);
  }

  return FALSE;
}

/** Free up the statement.

  Iterate through the statement's child list, and free all
  allocated memory.

  @param [in]  Statement      Statement to be free'd up

**/
static
VOID
DynHiiFreeStatement (
  IN DYN_HII_STATEMENT  *Statement
  )
{
  LIST_ENTRY        *Link;
  LIST_ENTRY        *Next;
  DYN_HII_NODE_HDR  *Hdr;

  Link = GetFirstNode (&Statement->ChildList);
  while (!IsNull (&Statement->ChildList, Link)) {
    Next = GetNextNode (&Statement->ChildList, Link);
    Hdr  = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    RemoveEntryList (Link);

    switch (Hdr->Type) {
      case DynHiiNodeCondition:
        DynHiiFreeCondition ((DYN_HII_CONDITION *)Hdr);
        break;

      case DynHiiNodeOption:
        FreePool ((DYN_HII_ONE_OF_OPTION *)Hdr);
        break;

      case DynHiiNodeDefault:
        FreePool ((DYN_HII_DEFAULT *)Hdr);
        break;

      default:
        ASSERT (0);
        FreePool (Hdr);
        break;
    }

    Link = Next;
  }

  FreePool (Statement);
}

/** Free up the form.

  Iterate through the form's child list, and free all allocated memory.

  @param [in]  Form      Form to be free'd up

**/
static
VOID
DynHiiFreeForm (
  IN DYN_HII_FORM  *Form
  )
{
  LIST_ENTRY        *Link;
  LIST_ENTRY        *Next;
  DYN_HII_NODE_HDR  *Hdr;

  Link = GetFirstNode (&Form->ChildList);
  while (!IsNull (&Form->ChildList, Link)) {
    Next = GetNextNode (&Form->ChildList, Link);
    Hdr  = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    RemoveEntryList (Link);

    switch (Hdr->Type) {
      case DynHiiNodeCondition:
        DynHiiFreeCondition ((DYN_HII_CONDITION *)Hdr);
        break;

      case DynHiiNodeStatement:
        DynHiiFreeStatement ((DYN_HII_STATEMENT *)Hdr);
        break;

      default:
        ASSERT (0);
        FreePool (Hdr);
        break;
    }

    Link = Next;
  }

  FreePool (Form);
}

/** Free up the conditional child list.

  Iterate through the conditional child list,
  and free all allocated memory.

  @param [in]  ChildList      Child list to be free'd up

**/
static
VOID
DynHiiFreeConditionChildList (
  IN LIST_ENTRY  *ChildList
  )
{
  LIST_ENTRY        *Link;
  LIST_ENTRY        *Next;
  DYN_HII_NODE_HDR  *Hdr;

  Link = GetFirstNode (ChildList);
  while (!IsNull (ChildList, Link)) {
    Next = GetNextNode (ChildList, Link);
    Hdr  = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    RemoveEntryList (Link);

    switch (Hdr->Type) {
      case DynHiiNodeForm:
        DynHiiFreeForm ((DYN_HII_FORM *)Hdr);
        break;

      case DynHiiNodeCondition:
        DynHiiFreeCondition ((DYN_HII_CONDITION *)Hdr);
        break;

      case DynHiiNodeStatement:
        DynHiiFreeStatement ((DYN_HII_STATEMENT *)Hdr);
        break;

      case DynHiiNodeOption:
        FreePool ((DYN_HII_ONE_OF_OPTION *)Hdr);
        break;

      case DynHiiNodeDefault:
        FreePool ((DYN_HII_DEFAULT *)Hdr);
        break;

      default:
        ASSERT (0);
        FreePool (Hdr);
        break;
    }

    Link = Next;
  }
}

/** Free up the condition's expression list.

  Iterate through the conditional expression list,
  and free all allocated memory.

  @param [in]  ExprList   Expression list to be free'd up

**/
static
VOID
DynHiiFreeConditionExprList (
  IN LIST_ENTRY  *ExprList
  )
{
  LIST_ENTRY          *Link;
  LIST_ENTRY          *Next;
  DYN_HII_NODE_HDR    *Hdr;
  DYN_HII_EXPRESSION  *Expr;

  Link = GetFirstNode (ExprList);
  while (!IsNull (ExprList, Link)) {
    Next = GetNextNode (ExprList, Link);
    Hdr  = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    RemoveEntryList (Link);

    switch (Hdr->Type) {
      case DynHiiNodeExpression:
        Expr = (DYN_HII_EXPRESSION *)Hdr;
        if ((Expr->ExpressionType == DynHiiExprEqIdValList) &&
            (Expr->Data.EqIdValList.ValueList != NULL))
        {
          FreePool (Expr->Data.EqIdValList.ValueList);
        }

        FreePool (Expr);
        break;

      default:
        ASSERT (0);
        FreePool (Hdr);
        break;
    }

    Link = Next;
  }
}

/** Free up the conditional.

  Iterate through the conditional child and expression lists,
  and free all allocated memory.

  @param [in]  Condition      Condition to be free'd up

**/
static
VOID
DynHiiFreeCondition (
  IN DYN_HII_CONDITION  *Condition
  )
{
  DynHiiFreeConditionExprList (&Condition->ExpressionList);
  DynHiiFreeConditionChildList (&Condition->ChildList);

  FreePool (Condition);
}

/** Free all the added Variable Stores.

  Iterate through the varstore list, and free all allocated memory.

  @param [in]  VarstoreList  List of variable stores that need to be
                             freed up.

**/
static
VOID
DynHiiFreeVarstoreList (
  IN LIST_ENTRY  *VarstoreList
  )
{
  CHAR8             *Name;
  LIST_ENTRY        *Link;
  LIST_ENTRY        *Next;
  DYN_HII_VARSTORE  *Varstore;

  if (VarstoreList == NULL) {
    return;
  }

  Link = GetFirstNode (VarstoreList);
  while (!IsNull (VarstoreList, Link)) {
    Next     = GetNextNode (VarstoreList, Link);
    Varstore = BASE_CR (Link, DYN_HII_VARSTORE, Hdr.Link);

    if ((Varstore->VarstoreType == DynHiiVarstoreBuffer) ||
        (Varstore->VarstoreType == DynHiiVarstoreEfi))
    {
      Name = Varstore->VarstoreType == DynHiiVarstoreBuffer ?
             Varstore->Data.Buffer.Name : Varstore->Data.Efi.Name;
      FreePool (Name);
    }

    RemoveEntryList (Link);
    FreePool (Varstore);
    Link = Next;
  }
}

/** Free all the added Default Stores.


  Iterate through the default store list, and free all allocated memory.

  @param [in]  DefaultStoreList  List of default stores that need to be
                                 freed up.

**/
static
VOID
DynHiiFreeDefaultStoreList (
  IN LIST_ENTRY  *DefaultStoreList
  )
{
  LIST_ENTRY            *Link;
  LIST_ENTRY            *Next;
  DYN_HII_DEFAULTSTORE  *DefaultStore;

  if (DefaultStoreList == NULL) {
    return;
  }

  Link = GetFirstNode (DefaultStoreList);
  while (!IsNull (DefaultStoreList, Link)) {
    Next         = GetNextNode (DefaultStoreList, Link);
    DefaultStore = BASE_CR (Link, DYN_HII_DEFAULTSTORE, Hdr.Link);
    RemoveEntryList (Link);
    FreePool (DefaultStore);
    Link = Next;
  }
}

/** Free all the formset children nodes

  Iterate through the formset child list, and free all allocated
  memory.

  @param [in]  ChildList    List of formset child nodes that need
                            to be freed up.

**/
static
VOID
DynHiiFreeFormsetChildren (
  IN LIST_ENTRY  *ChildList
  )
{
  LIST_ENTRY        *Link;
  LIST_ENTRY        *Next;
  DYN_HII_NODE_HDR  *Hdr;

  Link = GetFirstNode (ChildList);
  while (!IsNull (ChildList, Link)) {
    Next = GetNextNode (ChildList, Link);
    Hdr  = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    RemoveEntryList (Link);

    switch (Hdr->Type) {
      case DynHiiNodeCondition:
        DynHiiFreeCondition ((DYN_HII_CONDITION *)Hdr);
        break;

      case DynHiiNodeForm:
        DynHiiFreeForm ((DYN_HII_FORM *)Hdr);
        break;

      default:
        ASSERT (0);
        FreePool (Hdr);
        break;
    }

    Link = Next;
  }
}

/** Add a Statement/Question to a Form.

  Create a HII Statement/Question and add it to the given Form.

  @param [in]  ParentHandle      Parent under which Statement is to be added.
  @param [in]  StatementType     Type of statement to be added.
  @param [in]  StatementData     Data of the corresponding Statement to be added.
  @param [out] StatementHandle   Optional statement handle for storing the
                                 statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameter is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
static
EFI_STATUS
EFIAPI
DynHiiAddStatement (
  IN  DYN_HII_HANDLE          ParentHandle,
  IN  DYN_HII_STATEMENT_TYPE  StatementType,
  IN  DYN_HII_STATEMENT_DATA  *StatementData,
  OUT DYN_HII_HANDLE          *StatementHandle  OPTIONAL
  )
{
  LIST_ENTRY               *ChildList;
  EFI_STATUS               Status;
  DYN_HII_FORMSET          *Formset;
  DYN_HII_NODE_HDR         *Hdr;
  DYN_HII_STATEMENT        *NewStmt;
  DYN_HII_QUESTION_ID_BUF  *QuestionIds;
  DYN_HII_STATEMENT_DATA   *NewStatementData;

  if (StatementHandle != NULL) {
    *StatementHandle = NULL;
  }

  ASSERT (ParentHandle != NULL);
  Hdr = ParentHandle;

  if (Hdr->FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (StatementData == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  NewStmt = AllocateZeroPool (sizeof (*NewStmt));
  if (NewStmt == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NewStmt->Hdr.Type          = DynHiiNodeStatement;
  NewStmt->Hdr.Scope         = TRUE;
  NewStmt->Hdr.FormsetHandle = Hdr->FormsetHandle;
  InitializeListHead (&NewStmt->Hdr.Link);

  NewStmt->StatementType    = StatementType;
  NewStmt->Data.QuestionHdr = StatementData->QuestionHdr;

  InitializeListHead (&NewStmt->ChildList);

  NewStatementData = &NewStmt->Data;
  // Type-specific defaults.
  switch (StatementType) {
    case DynHiiStCheckbox:
      NewStatementData->Statement.Checkbox = StatementData->Statement.Checkbox;
      break;

    case DynHiiStNumeric:
      NewStatementData->Statement.Numeric = StatementData->Statement.Numeric;
      break;

    case DynHiiStRef:
      NewStmt->Hdr.Scope              = FALSE;
      NewStatementData->Statement.Ref = StatementData->Statement.Ref;
      break;

    case DynHiiStOneOf:
      NewStatementData->Statement.OneOf = StatementData->Statement.OneOf;
      break;

    case DynHiiStSubtitle:
      NewStmt->Hdr.Scope                   = FALSE;
      NewStatementData->Statement.Subtitle = StatementData->Statement.Subtitle;
      break;

    default:
      Status = EFI_UNSUPPORTED;
      goto err_out;
      break;
  }

  if (IsTypeQuestion (StatementType)) {
    Formset     = Hdr->FormsetHandle;
    QuestionIds = &Formset->QuestionIdArr;
    Status      = DynHiiQuestionIdCheck (
                    QuestionIds,
                    StatementData->QuestionHdr.QuestionId
                    );
    if (EFI_ERROR (Status)) {
      goto err_out;
    }
  }

  ChildList = DynHiiGetNodeChildList (ParentHandle);
  if (ChildList == NULL) {
    Status = EFI_INVALID_PARAMETER;
    goto err_out;
  }

  InsertTailList (ChildList, &NewStmt->Hdr.Link);

  if (StatementHandle != NULL) {
    *StatementHandle = NewStmt;
  }

  return EFI_SUCCESS;

err_out:
  FreePool (NewStmt);

  return Status;
}

/** Add the Varstore Name.

  Add the name of the variable store.

  @param [in]   Name               Ascii name of the varstore.
  @param [out]  VarstoreName       Pointer to the varstore name data structure.

  @retval  EFI_SUCCESS            The varstore was created successfully.
  @retval  EFI_INVALID_PARAMETER  The Name is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
static
EFI_STATUS
EFIAPI
DynHiiAddVarstoreName (
  IN   CONST   CHAR8  *Name,
  OUT          CHAR8  **VarstoreName
  )
{
  UINTN       StrBytes;
  EFI_STATUS  Status;

  StrBytes = AsciiStrSize (Name);
  if (StrBytes == 0) {
    return EFI_INVALID_PARAMETER;
  }

  *VarstoreName = AllocateZeroPool (StrBytes);
  if (*VarstoreName == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Status = AsciiStrCpyS (*VarstoreName, StrBytes, Name);
  if (EFI_ERROR (Status)) {
    FreePool (*VarstoreName);
  }

  return Status;
}

/** Get a Form from a given parent handle.

  Get a form from the given parenthandle.

  @param [in]  ParentHandle      Handle to the parent node from which the
                                 form is to be fetched.
  @param [in]  FormId            The form ID of the required form.

  @retval  A pointer to the form object or NULL if form not found.

**/
DYN_HII_HANDLE
EFIAPI
DynHiiGetForm (
  IN  DYN_HII_HANDLE  ParentHandle,
  IN  EFI_FORM_ID     FormId
  )
{
  LIST_ENTRY         *List;
  LIST_ENTRY         *Link;
  DYN_HII_FORM       *Form;
  DYN_HII_FORMSET    *Formset;
  DYN_HII_NODE_HDR   *Hdr;
  DYN_HII_CONDITION  *Condition;

  Hdr = ParentHandle;

  if (Hdr == NULL) {
    return NULL;
  }

  if (Hdr->Type == DynHiiNodeFormset) {
    Formset = ParentHandle;
    List    = &Formset->ChildList;
  } else if (Hdr->Type == DynHiiNodeCondition) {
    Condition = ParentHandle;
    List      = &Condition->ChildList;
  } else {
    return NULL;
  }

  Link = GetFirstNode (List);
  while (!IsNull (List, Link)) {
    Hdr = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    if (Hdr->Type == DynHiiNodeForm) {
      Form = (DYN_HII_FORM *)Hdr;

      if (Form->FormId == FormId) {
        return Form;
      }
    }

    Link = GetNextNode (List, Link);
  }

  return NULL;
}

/** Get a question from a given parent

  Search for a question ID under the parent handle.

  @param [in]  ParentHandle      Handle to the parent node from
                                 which the question is to be fetched.
  @param [in]  QuestionId        The question ID of the required
                                 question.

  @retval  A pointer to the question object or NULL if form not found.

**/
DYN_HII_HANDLE
EFIAPI
DynHiiGetQuestion (
  IN  DYN_HII_HANDLE   ParentHandle,
  IN  EFI_QUESTION_ID  QuestionId
  )
{
  LIST_ENTRY               *List;
  LIST_ENTRY               *Link;
  DYN_HII_FORM             *Form;
  DYN_HII_NODE_HDR         *Hdr;
  DYN_HII_STATEMENT        *Statement;
  DYN_HII_CONDITION        *Condition;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  Hdr = ParentHandle;

  if (Hdr == NULL) {
    return NULL;
  }

  if (Hdr->Type == DynHiiNodeForm) {
    Form = ParentHandle;
    List = &Form->ChildList;
  } else if (Hdr->Type == DynHiiNodeCondition) {
    Condition = ParentHandle;
    List      = &Condition->ChildList;
  } else {
    return NULL;
  }

  Link = GetFirstNode (List);
  while (!IsNull (List, Link)) {
    Hdr = BASE_CR (Link, DYN_HII_NODE_HDR, Link);
    if (Hdr->Type == DynHiiNodeStatement) {
      Statement = (DYN_HII_STATEMENT *)Hdr;

      QuestionHdr = &Statement->Data.QuestionHdr;
      if (QuestionHdr->QuestionId == QuestionId) {
        return Statement;
      }
    }

    Link = GetNextNode (List, Link);
  }

  return NULL;
}

/** Create a HII Formset.

  Create a HII Formset under which other HII nodes can
  be added subsequently.

  @param [in]  FormsetGuid      Formset GUID
  @param [in]  ClassGuid        Pointer to an array of Class GUIDs, if any.
  @param [in]  Title            String ID to the Formset title text.
  @param [in]  Help             String ID to the Formset help text.
  @param [in]  ClassGuidCount   Number of Class GUIDs(can be 0 - 3).
  @param [out] FormsetHandle    The Formset object created by the function.


  @retval  EFI_SUCCESS            The Formset was created successfully.
  @retval  EFI_INVALID_PARAMETER  The FormsetGuid or Formset is NULL, or the
                                  ClassGuidCount > 3.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiCreateFormSet (
  IN  CONST EFI_GUID  *FormsetGuid,
  IN  CONST EFI_GUID  *ClassGuid,
  IN  EFI_STRING_ID   Title,
  IN  EFI_STRING_ID   Help,
  IN  UINT8           ClassGuidCount,
  OUT DYN_HII_HANDLE  *FormsetHandle
  )
{
  UINT8            Idx;
  EFI_STATUS       Status;
  DYN_HII_FORMSET  *NewFormset;

  if ((FormsetHandle == NULL) || (FormsetGuid == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  if ((ClassGuidCount > 0) && (ClassGuid == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  if (ClassGuidCount > MAX_FORMSET_CLASS_GUID) {
    return EFI_INVALID_PARAMETER;
  }

  NewFormset = AllocateZeroPool (sizeof (*NewFormset));
  if (NewFormset == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NewFormset->Hdr.Type          = DynHiiNodeFormset;
  NewFormset->Hdr.Scope         = TRUE;
  NewFormset->Hdr.FormsetHandle = NewFormset;
  InitializeListHead (&NewFormset->Hdr.Link);

  CopyGuid (&NewFormset->FormsetGuid, FormsetGuid);
  NewFormset->Title          = Title;
  NewFormset->Help           = Help;
  NewFormset->FormIdCounter  = 0;
  NewFormset->ClassGuidCount = ClassGuidCount;

  for (Idx = 0; Idx < ClassGuidCount; Idx++) {
    CopyGuid (&NewFormset->ClassGuid[Idx], &ClassGuid[Idx]);
  }

  Status = DynHiiQuestionIdBufInit (&NewFormset->QuestionIdArr);
  if (EFI_ERROR (Status)) {
    FreePool (NewFormset);
    return Status;
  }

  InitializeListHead (&NewFormset->ChildList);
  InitializeListHead (&NewFormset->VarstoreList);
  InitializeListHead (&NewFormset->DefaultstoreList);

  *FormsetHandle = NewFormset;

  return EFI_SUCCESS;
}

/** Add a form to a Formset.

  Create a HII Form and add it to the given Formset.

  @param [in]   ParentHandle     Parent handle under which Form is
                                 to be added.
  @param [in]   Title            String ID to the Form's title text.
  @param [out]  FormId           Form Identifier.

  @retval  EFI_SUCCESS            The Form was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameters is
                                  invalid.
  @retval  EFI_BAD_BUFFER_SIZE    Number of forms added exceeds max
                                  allowed limit.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddForm (
  IN   DYN_HII_HANDLE  ParentHandle,
  IN   EFI_STRING_ID   Title,
  OUT  EFI_FORM_ID     *FormId
  )
{
  LIST_ENTRY         *ChildList;
  DYN_HII_FORM       *NewForm;
  DYN_HII_FORMSET    *Formset;
  DYN_HII_NODE_HDR   *Hdr;
  DYN_HII_CONDITION  *Condition;

  if ((ParentHandle == NULL) || (FormId == NULL)) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeForm, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  Hdr = ParentHandle;

  if (Hdr->FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Hdr->Type == DynHiiNodeCondition) {
    Condition = (DYN_HII_CONDITION *)Hdr;

    if ((Condition->ConditionType != DynHiiConditionSuppressIf) &&
        (Condition->ConditionType != DynHiiConditionDisableIf))
    {
      return EFI_INVALID_PARAMETER;
    }
  }

  Formset = (DYN_HII_FORMSET *)Hdr->FormsetHandle;

  if (Formset->FormIdCounter == MAX_UINT16) {
    return EFI_BAD_BUFFER_SIZE;
  }

  NewForm = AllocateZeroPool (sizeof (*NewForm));
  if (NewForm == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NewForm->Hdr.Type          = DynHiiNodeForm;
  NewForm->Hdr.Scope         = TRUE;
  NewForm->Hdr.FormsetHandle = Formset;
  InitializeListHead (&NewForm->Hdr.Link);

  NewForm->FormId = ++Formset->FormIdCounter;
  NewForm->Title  = Title;
  InitializeListHead (&NewForm->ChildList);

  ChildList = DynHiiGetNodeChildList (ParentHandle);
  if (ChildList == NULL) {
    FreePool (NewForm);
    return EFI_INVALID_PARAMETER;
  }

  InsertTailList (ChildList, &NewForm->Hdr.Link);

  *FormId = NewForm->FormId;

  return EFI_SUCCESS;
}

/** Add a Subtitle statement to a Form.

  Create a HII Subtitle statement and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to
                                be added.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  SubtitleFlags    The flags for subtitle opcode.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameter is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddSubtitle (
  IN   DYN_HII_HANDLE  ParentHandle,
  IN   EFI_STRING_ID   Prompt,
  IN   EFI_STRING_ID   Help,
  IN   UINT8           SubtitleFlags,
  OUT  DYN_HII_HANDLE  *StatementHandle  OPTIONAL
  )
{
  UINT8                   InvalidStFlags;
  DYN_HII_STATEMENT_DATA  StatementData;
  DYN_HII_SUBTITLE_DATA   *Subtitle;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidStFlags = (UINT8) ~(EFI_IFR_FLAGS_HORIZONTAL);
  if ((SubtitleFlags & InvalidStFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  Subtitle = &StatementData.Statement.Subtitle;

  Subtitle->Prompt = Prompt;
  Subtitle->Help   = Help;
  Subtitle->Flags  = SubtitleFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStSubtitle,
           &StatementData,
           StatementHandle
           );
}

/** Add a Checkbox Question to a Form.

  Create a HII Checkbox Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  VarstoreId       The variable store ID.
  @param [in]  VarOffsetName    Offset in Storage or String ID of the name (VarName)
                                for the name/value pair.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  CheckboxFlags    The flags for checkbox opcode.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameter is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddCheckbox (
  IN   DYN_HII_HANDLE   ParentHandle,
  IN   EFI_QUESTION_ID  QuestionId,
  IN   EFI_VARSTORE_ID  VarstoreId,
  IN   UINT16           VarOffsetName,
  IN   EFI_STRING_ID    Prompt,
  IN   EFI_STRING_ID    Help,
  IN   UINT8            QuestionFlags,
  IN   UINT8            CheckboxFlags,
  OUT  DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  UINT8                    InvalidCbFlags;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED |
                             EFI_IFR_FLAG_REST_STYLE);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidCbFlags = (UINT8) ~(EFI_IFR_CHECKBOX_DEFAULT |
                             EFI_IFR_CHECKBOX_DEFAULT_MFG);

  if ((CheckboxFlags & InvalidCbFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt          = Prompt;
  QuestionHdr->Header.Help            = Help;
  QuestionHdr->QuestionId             = QuestionId;
  QuestionHdr->VarStoreId             = VarstoreId;
  QuestionHdr->Flags                  = QuestionFlags;
  QuestionHdr->VarStoreInfo.VarOffset = VarOffsetName;

  StatementData.Statement.Checkbox.Flags = CheckboxFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStCheckbox,
           &StatementData,
           StatementHandle
           );
}

/** Add a Numeric Question to a Form.

  Create a HII Numeric Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  VarstoreId       The variable store ID.
  @param [in]  VarOffsetName    Offset in Storage or String ID of the name (VarName)
                                for the name/value pair.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  NumericFlags     The flags for numeric opcode.
  @param [in]  Minimum          The numeric minimum value.
  @param [in]  Maximum          The numeric maximum value.
  @param [in]  Step             The numeric step for edit.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameter is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddNumeric (
  IN   DYN_HII_HANDLE   ParentHandle,
  IN   EFI_QUESTION_ID  QuestionId,
  IN   EFI_VARSTORE_ID  VarstoreId,
  IN   UINT16           VarOffsetName,
  IN   EFI_STRING_ID    Prompt,
  IN   EFI_STRING_ID    Help,
  IN   UINT8            QuestionFlags,
  IN   UINT8            NumericFlags,
  IN   UINT64           Minimum,
  IN   UINT64           Maximum,
  IN   UINT64           Step,
  OUT  DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_NUMERIC_DATA     *Numeric;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED |
                             EFI_IFR_FLAG_REST_STYLE);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  if ((NumericFlags & ~NUMERIC_FLAGS_MASK) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  if ((NumericFlags & EFI_IFR_DISPLAY) == EFI_IFR_DISPLAY) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt          = Prompt;
  QuestionHdr->Header.Help            = Help;
  QuestionHdr->QuestionId             = QuestionId;
  QuestionHdr->VarStoreId             = VarstoreId;
  QuestionHdr->Flags                  = QuestionFlags;
  QuestionHdr->VarStoreInfo.VarOffset = VarOffsetName;

  Numeric           = &StatementData.Statement.Numeric;
  Numeric->Flags    = NumericFlags;
  Numeric->MinValue = Minimum;
  Numeric->MaxValue = Maximum;
  Numeric->Step     = Step;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStNumeric,
           &StatementData,
           StatementHandle
           );
}

/** Add a Ref Question to a Form.

  Create a HII Ref Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  RefFormId        Target Form ID.
                                If its value is zero, then the link refers to
                                the top of the form.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_UNSUPPORTED        The Ref type is unsupported.
  @retval  EFI_INVALID_PARAMETER  One of the input parameters is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddRef (
  IN   DYN_HII_HANDLE   ParentHandle,
  IN   EFI_QUESTION_ID  QuestionId,
  IN   EFI_STRING_ID    Prompt,
  IN   EFI_STRING_ID    Help,
  IN   UINT8            QuestionFlags,
  IN   EFI_FORM_ID      RefFormId,
  OUT  DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_REF_DATA         *Ref;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  Ref = &StatementData.Statement.Ref;

  Ref->RefType = DynHiiRef1;
  Ref->FormId  = RefFormId;

  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt = Prompt;
  QuestionHdr->Header.Help   = Help;
  QuestionHdr->QuestionId    = QuestionId;
  QuestionHdr->Flags         = QuestionFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStRef,
           &StatementData,
           StatementHandle
           );
}

/** Add a Ref2 Question to a Form.

  Create a HII Ref2 Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  RefFormId        Target Form ID.
  @param [in]  RefQuestionId    Target Question ID.
                                If its value is zero, then the link refers to
                                the top of the form.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameters is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddRef2 (
  IN   DYN_HII_HANDLE   ParentHandle,
  IN   EFI_QUESTION_ID  QuestionId,
  IN   EFI_STRING_ID    Prompt,
  IN   EFI_STRING_ID    Help,
  IN   UINT8            QuestionFlags,
  IN   EFI_FORM_ID      RefFormId,
  IN   EFI_QUESTION_ID  RefQuestionId,
  OUT  DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_REF_DATA         *Ref;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  Ref = &StatementData.Statement.Ref;

  Ref->RefType    = DynHiiRef2;
  Ref->FormId     = RefFormId;
  Ref->QuestionId = RefQuestionId;

  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt = Prompt;
  QuestionHdr->Header.Help   = Help;
  QuestionHdr->QuestionId    = QuestionId;
  QuestionHdr->Flags         = QuestionFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStRef,
           &StatementData,
           StatementHandle
           );
}

/** Add a Ref3 Question to a Form.

  Create a HII Ref3 Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  RefFormId        Target Form ID.
  @param [in]  RefQuestionId    Target Question ID.
                                If its value is zero, then the link refers to
                                the top of the form.
  @param [in]  RefFormsetId     Target Formset GUID.
                                If its value is NULL, and RefDevicePath is zero,
                                then the link is to the current form set.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameters is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddRef3 (
  IN          DYN_HII_HANDLE   ParentHandle,
  IN          EFI_QUESTION_ID  QuestionId,
  IN          EFI_STRING_ID    Prompt,
  IN          EFI_STRING_ID    Help,
  IN          UINT8            QuestionFlags,
  IN          EFI_FORM_ID      RefFormId,
  IN          EFI_QUESTION_ID  RefQuestionId,
  IN  CONST   EFI_GUID         *RefFormsetId,
  OUT         DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_REF_DATA         *Ref;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (RefFormsetId == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  Ref = &StatementData.Statement.Ref;

  Ref->RefType    = DynHiiRef3;
  Ref->FormId     = RefFormId;
  Ref->QuestionId = RefQuestionId;
  CopyMem (&Ref->FormSetGuid, RefFormsetId, sizeof (EFI_GUID));

  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt = Prompt;
  QuestionHdr->Header.Help   = Help;
  QuestionHdr->QuestionId    = QuestionId;
  QuestionHdr->Flags         = QuestionFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStRef,
           &StatementData,
           StatementHandle
           );
}

/** Add a Ref4 Question to a Form.

  Create a HII Ref4 Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  RefFormId        Target Form ID.
  @param [in]  RefQuestionId    Target Question ID.
                                If its value is zero, then the link refers to
                                the top of the form.
  @param [in]  RefFormsetId     Target Formset GUID.
                                If its value is NULL, and RefDevicePath is zero,
                                then the link is to the current form set.
  @param [in]  RefDevicePath    The string ID that specifies the string
                                containing the text representation of the device
                                path to which the form set containing the form
                                specified by FormId. If its value is zero,
                                then the link refers to the current page.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  One of the input parameters is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddRef4 (
  IN          DYN_HII_HANDLE   ParentHandle,
  IN          EFI_QUESTION_ID  QuestionId,
  IN          EFI_STRING_ID    Prompt,
  IN          EFI_STRING_ID    Help,
  IN          UINT8            QuestionFlags,
  IN          EFI_FORM_ID      RefFormId,
  IN          EFI_QUESTION_ID  RefQuestionId,
  IN  CONST   EFI_GUID         *RefFormsetId,
  IN          EFI_STRING_ID    RefDevicePath,
  OUT         DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_REF_DATA         *Ref;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (RefDevicePath == 0) {
    return EFI_INVALID_PARAMETER;
  }

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  Ref = &StatementData.Statement.Ref;

  Ref->RefType    = DynHiiRef4;
  Ref->FormId     = RefFormId;
  Ref->QuestionId = RefQuestionId;
  Ref->DevicePath = RefDevicePath;
  if (RefFormsetId != NULL) {
    CopyMem (&Ref->FormSetGuid, RefFormsetId, sizeof (EFI_GUID));
  }

  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt = Prompt;
  QuestionHdr->Header.Help   = Help;
  QuestionHdr->QuestionId    = QuestionId;
  QuestionHdr->Flags         = QuestionFlags;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStRef,
           &StatementData,
           StatementHandle
           );
}

/** Add a Ref5 Question to a Form.

  Create a HII Ref5 Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_UNSUPPORTED        The Ref type is unsupported.

**/
EFI_STATUS
EFIAPI
DynHiiAddRef5 (
  IN          DYN_HII_HANDLE   ParentHandle,
  IN          EFI_QUESTION_ID  QuestionId,
  IN          EFI_STRING_ID    Prompt,
  IN          EFI_STRING_ID    Help,
  IN          UINT8            QuestionFlags,
  OUT         DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  return EFI_UNSUPPORTED;
}

/** Add a OneOf Question to a Form.

  Create a HII OneOf Question and add it to the given Form.

  @param [in]  ParentHandle     Parent handle under which Statement is to be
                                added.
  @param [in]  QuestionId       The question ID.
  @param [in]  VarstoreId       The variable store ID.
  @param [in]  VarOffsetName    Offset in Storage or String ID of the name (VarName)
                                for the name/value pair.
  @param [in]  Prompt           The string ID for Prompt.
  @param [in]  Help             The string ID for Help.
  @param [in]  QuestionFlags    The flags in Question Header.
  @param [in]  OneOfFlags       The flags for one-of opcode.
  @param [in]  ValueType        The value type taken by the one-of opcode.
  @param [out] StatementHandle  Optional statement handle for storing the
                                statement node.

  @retval  EFI_SUCCESS            The Statement was created successfully.
  @retval  EFI_INVALID_PARAMETER  The Form is NULL.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddOneOf (
  IN   DYN_HII_HANDLE   ParentHandle,
  IN   EFI_QUESTION_ID  QuestionId,
  IN   EFI_VARSTORE_ID  VarstoreId,
  IN   UINT16           VarOffsetName,
  IN   EFI_STRING_ID    Prompt,
  IN   EFI_STRING_ID    Help,
  IN   UINT8            QuestionFlags,
  IN   UINT8            OneOfFlags,
  IN   UINT8            ValueType,
  OUT  DYN_HII_HANDLE   *StatementHandle  OPTIONAL
  )
{
  UINT8                    InvalidQtFlags;
  DYN_HII_ONE_OF_DATA      *OneOf;
  DYN_HII_STATEMENT_DATA   StatementData;
  EFI_IFR_QUESTION_HEADER  *QuestionHdr;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeStatement, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  InvalidQtFlags = (UINT8) ~(EFI_IFR_FLAG_READ_ONLY |
                             EFI_IFR_FLAG_CALLBACK |
                             EFI_IFR_FLAG_RESET_REQUIRED |
                             EFI_IFR_FLAG_REST_STYLE |
                             EFI_IFR_FLAG_OPTIONS_ONLY);

  if ((QuestionFlags & InvalidQtFlags) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  if ((OneOfFlags & ~NUMERIC_FLAGS_MASK) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  // Only numeric values supported with options
  if ((ValueType != EFI_IFR_TYPE_NUM_SIZE_8) &&
      (ValueType != EFI_IFR_TYPE_NUM_SIZE_16) &&
      (ValueType != EFI_IFR_TYPE_NUM_SIZE_32) &&
      (ValueType != EFI_IFR_TYPE_NUM_SIZE_64))
  {
    return EFI_INVALID_PARAMETER;
  }

  if ((OneOfFlags & EFI_IFR_NUMERIC_SIZE) != ValueType) {
    return EFI_INVALID_PARAMETER;
  }

  ZeroMem (&StatementData, sizeof (DYN_HII_STATEMENT_DATA));
  QuestionHdr = &StatementData.QuestionHdr;

  QuestionHdr->Header.Prompt          = Prompt;
  QuestionHdr->Header.Help            = Help;
  QuestionHdr->QuestionId             = QuestionId;
  QuestionHdr->VarStoreId             = VarstoreId;
  QuestionHdr->Flags                  = QuestionFlags;
  QuestionHdr->VarStoreInfo.VarOffset = VarOffsetName;

  OneOf            = &StatementData.Statement.OneOf;
  OneOf->Flags     = OneOfFlags;
  OneOf->ValueType = ValueType;

  return DynHiiAddStatement (
           ParentHandle,
           DynHiiStOneOf,
           &StatementData,
           StatementHandle
           );
}

/** Add an Option to a Question.

  Create a HII Option and add it to the given Statement. Currently, adding
  of options only to the OneOf question type is supported.

  @param [in]  ParentHandle     Parent handle under which option is to
                                be added.
  @param [in]  Text             The string ID for the option description.
  @param [in]  Flags            Flags associated with the option.
  @param [in]  Type             Type of data in the value field.
  @param [in]  Value            Value of the Option.

  @retval  EFI_SUCCESS            The Option was created successfully.
  @retval  EFI_INVALID_PARAMETER  The any input parameter is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddOption (
  IN  DYN_HII_HANDLE      ParentHandle,
  IN  EFI_STRING_ID       Text,
  IN  UINT8               Flags,
  IN  UINT8               Type,
  IN  EFI_IFR_TYPE_VALUE  Value
  )
{
  UINT64                 OptionValue;
  LIST_ENTRY             *ChildList;
  DYN_HII_NODE_HDR       *Hdr;
  DYN_HII_STATEMENT      *Statement;
  DYN_HII_CONDITION      *Condition;
  DYN_HII_ONE_OF_DATA    *OneOf;
  DYN_HII_ONE_OF_OPTION  *NewOption;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeOption, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  Hdr = ParentHandle;
  if (Hdr->FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Hdr->Type == DynHiiNodeCondition) {
    Condition = (DYN_HII_CONDITION *)Hdr;

    if ((Condition->ConditionType != DynHiiConditionSuppressIf) &&
        (Condition->ConditionType != DynHiiConditionGrayOutIf) &&
        (Condition->ConditionType != DynHiiConditionDisableIf))
    {
      return EFI_INVALID_PARAMETER;
    }
  }

  Statement = (DYN_HII_STATEMENT *)DynHiiGetConditionAncestorNode (
                                     ParentHandle,
                                     DynHiiNodeStatement
                                     );
  if (Statement == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  /// For now, it is only the OneOf question type that
  /// will use the Option
  if (Statement->StatementType != DynHiiStOneOf) {
    return EFI_INVALID_PARAMETER;
  }

  OneOf = &Statement->Data.Statement.OneOf;
  if (OneOf->ValueType != Type) {
    return EFI_INVALID_PARAMETER;
  }

  if ((Flags & ~DYN_HII_VALID_OPTION_FLAGS) != 0) {
    return EFI_INVALID_PARAMETER;
  }

  // Only numeric values supported with options
  if ((Type != EFI_IFR_TYPE_NUM_SIZE_8) &&
      (Type != EFI_IFR_TYPE_NUM_SIZE_16) &&
      (Type != EFI_IFR_TYPE_NUM_SIZE_32) &&
      (Type != EFI_IFR_TYPE_NUM_SIZE_64))
  {
    return EFI_INVALID_PARAMETER;
  }

  NewOption = AllocateZeroPool (sizeof (*NewOption));
  if (NewOption == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NewOption->Hdr.Type          = DynHiiNodeOption;
  NewOption->Hdr.Scope         = FALSE;
  NewOption->Hdr.FormsetHandle = Statement->Hdr.FormsetHandle;
  InitializeListHead (&NewOption->Hdr.Link);

  NewOption->Text  = Text;
  NewOption->Flags = Flags;
  NewOption->Type  = Type;
  NewOption->Value = Value;

  switch (Type) {
    case EFI_IFR_TYPE_NUM_SIZE_8:
      OptionValue = (UINT64)Value.u8;
      break;

    case EFI_IFR_TYPE_NUM_SIZE_16:
      OptionValue = (UINT64)Value.u16;
      break;

    case EFI_IFR_TYPE_NUM_SIZE_32:
      OptionValue = (UINT64)Value.u32;
      break;

    case EFI_IFR_TYPE_NUM_SIZE_64:
      OptionValue = Value.u64;
      break;
  }

  if (!OneOf->MinMaxSet) {
    OneOf->MinValue  = OptionValue;
    OneOf->MaxValue  = OptionValue;
    OneOf->MinMaxSet = TRUE;
  } else {
    if (OptionValue < OneOf->MinValue) {
      OneOf->MinValue = OptionValue;
    }

    if (OptionValue > OneOf->MaxValue) {
      OneOf->MaxValue = OptionValue;
    }
  }

  ChildList = DynHiiGetNodeChildList (ParentHandle);
  if (ChildList == NULL) {
    FreePool (NewOption);
    return EFI_INVALID_PARAMETER;
  }

  InsertTailList (ChildList, &NewOption->Hdr.Link);

  return EFI_SUCCESS;
}

/** Add a Default to a Question.

  Create a HII Default and add it to the given Statement.

  @param [in]  ParentHandle     Parent handle under which option is to be
                                added.
  @param [in]  DefaultId        The Default Store ID for this Default.
  @param [in]  Type             Type of data in the value field.
  @param [in]  Value            Value of the Default.

  @retval  EFI_SUCCESS            The Default was created successfully.
  @retval  EFI_INVALID_PARAMETER  The Statement is NULL.
  @retval  EFI_ALREADY_STARTED    The Default for the corresponding DefaultId
                                  has already been added for the Statement.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddDefault (
  IN  DYN_HII_HANDLE      ParentHandle,
  IN  UINT16              DefaultId,
  IN  UINT8               Type,
  IN  EFI_IFR_TYPE_VALUE  Value
  )
{
  LIST_ENTRY         *ChildList;
  DYN_HII_NODE_HDR   *Hdr;
  DYN_HII_DEFAULT    *NewDefault;
  DYN_HII_STATEMENT  *Statement;
  DYN_HII_CONDITION  *Condition;

  if (ParentHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (!IsParentValid (DynHiiNodeDefault, ParentHandle)) {
    return EFI_INVALID_PARAMETER;
  }

  Hdr = ParentHandle;
  if (Hdr->FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Hdr->Type == DynHiiNodeCondition) {
    Condition = (DYN_HII_CONDITION *)Hdr;

    if ((Condition->ConditionType != DynHiiConditionSuppressIf) &&
        (Condition->ConditionType != DynHiiConditionGrayOutIf) &&
        (Condition->ConditionType != DynHiiConditionDisableIf))
    {
      return EFI_INVALID_PARAMETER;
    }
  }

  Statement = (DYN_HII_STATEMENT *)DynHiiGetConditionAncestorNode (
                                     ParentHandle,
                                     DynHiiNodeStatement
                                     );
  if (Statement == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (Statement->Hdr.FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (IsDefaultPresent (&Statement->ChildList, DefaultId)) {
    return EFI_ALREADY_STARTED;
  }

  NewDefault = AllocateZeroPool (sizeof (*NewDefault));
  if (NewDefault == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  NewDefault->Hdr.Type          = DynHiiNodeDefault;
  NewDefault->Hdr.Scope         = FALSE;
  NewDefault->Hdr.FormsetHandle = Statement->Hdr.FormsetHandle;
  InitializeListHead (&NewDefault->Hdr.Link);
  InitializeListHead (&NewDefault->ChildList);

  NewDefault->DefaultId   = DefaultId;
  NewDefault->DefaultType = DynHiiDefaultLiteral;
  NewDefault->ValueType   = Type;
  NewDefault->Value       = Value;

  ChildList = DynHiiGetNodeChildList (ParentHandle);
  if (ChildList == NULL) {
    FreePool (NewDefault);
    return EFI_INVALID_PARAMETER;
  }

  InsertTailList (ChildList, &NewDefault->Hdr.Link);

  return EFI_SUCCESS;
}

/** Add a Buffer type Variable Store (Varstore) under a Formset.

  Add the buffer variable store under a formset.

  @param [in]  FormsetHandle      Formset handle under which Varstore is to be
                                  added.
  @param [in]  Guid               Varstore GUID.
  @param [in]  VarstoreId         Varstore ID.
  @param [in]  Size               Size of the varstore.
  @param [in]  Name               Ascii name of the varstore.

  @retval  EFI_SUCCESS            The varstore was created successfully.
  @retval  EFI_UNSUPPORTED        Adding Varstore of the given type is currently
                                  not supported.
  @retval  EFI_INVALID_PARAMETER  The VarstoreType, or any other input parameter
                                  is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddVarstoreBuffer (
  IN            DYN_HII_HANDLE   FormsetHandle,
  IN  CONST     EFI_GUID         *Guid,
  IN            EFI_VARSTORE_ID  VarstoreId,
  IN            UINT16           Size,
  IN  CONST     CHAR8            *Name
  )
{
  EFI_STATUS                    Status;
  DYN_HII_FORMSET               *Formset;
  DYN_HII_VARSTORE              *Varstore;
  DYN_HII_VARSTORE_BUFFER_DATA  *Buffer;

  Formset = FormsetHandle;
  if ((Formset == NULL) || (Formset->Hdr.Type != DynHiiNodeFormset)) {
    return EFI_INVALID_PARAMETER;
  }

  if ((Guid == NULL) || (Name == NULL) || (Size == 0) || (VarstoreId == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  if (Formset->Hdr.FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Status = DynHiiVarstoreIdCheck (&Formset->VarstoreList, VarstoreId);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Varstore = AllocateZeroPool (sizeof (*Varstore));
  if (Varstore == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Varstore->Hdr.Type          = DynHiiNodeVarstore;
  Varstore->Hdr.Scope         = FALSE;
  Varstore->Hdr.FormsetHandle = Formset->Hdr.FormsetHandle;
  InitializeListHead (&Varstore->Hdr.Link);

  Varstore->VarstoreType = DynHiiVarstoreBuffer;

  Buffer = &Varstore->Data.Buffer;

  CopyGuid (&Buffer->Guid, Guid);
  Buffer->VarstoreId = VarstoreId;
  Buffer->Size       = Size;

  Status = DynHiiAddVarstoreName (Name, &Buffer->Name);
  if (EFI_ERROR (Status)) {
    FreePool (Varstore);
    return Status;
  }

  InsertTailList (&Formset->VarstoreList, &Varstore->Hdr.Link);

  return EFI_SUCCESS;
}

/** Add an EFI type Variable Store (Varstore) under a Formset.

  Add the EFI variable store under a formset.

  @param [in]  FormsetHandle      Formset handle under which Varstore is to be
                                  added.
  @param [in]  Guid               Varstore GUID.
  @param [in]  VarstoreId         Varstore ID.
  @param [in]  Size               Size of the varstore.
  @param [in]  Attributes         Flags for the varstore.
  @param [in]  Name               Ascii name of the varstore.

  @retval  EFI_SUCCESS            The varstore was created successfully.
  @retval  EFI_UNSUPPORTED        Adding Varstore of the given type is currently
                                  not supported.
  @retval  EFI_INVALID_PARAMETER  The VarstoreType, or any other input parameter
                                  is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddVarstoreEfi (
  IN            DYN_HII_HANDLE   FormsetHandle,
  IN  CONST     EFI_GUID         *Guid,
  IN            EFI_VARSTORE_ID  VarstoreId,
  IN            UINT16           Size,
  IN            UINT32           Attributes,
  IN  CONST     CHAR8            *Name
  )
{
  EFI_STATUS                 Status;
  DYN_HII_FORMSET            *Formset;
  DYN_HII_VARSTORE           *Varstore;
  DYN_HII_VARSTORE_EFI_DATA  *Efi;

  Formset = FormsetHandle;
  if ((Formset == NULL) || (Formset->Hdr.Type != DynHiiNodeFormset)) {
    return EFI_INVALID_PARAMETER;
  }

  if ((Guid == NULL) || (Name == NULL) || (Size == 0) || (VarstoreId == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  if (Formset->Hdr.FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  Status = DynHiiVarstoreIdCheck (&Formset->VarstoreList, VarstoreId);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Varstore = AllocateZeroPool (sizeof (*Varstore));
  if (Varstore == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Varstore->VarstoreType      = DynHiiVarstoreEfi;
  Varstore->Hdr.Type          = DynHiiNodeVarstore;
  Varstore->Hdr.Scope         = FALSE;
  Varstore->Hdr.FormsetHandle = Formset->Hdr.FormsetHandle;
  InitializeListHead (&Varstore->Hdr.Link);

  Efi = &Varstore->Data.Efi;

  CopyGuid (&Efi->Guid, Guid);
  Efi->VarstoreId = VarstoreId;
  Efi->Size       = Size;
  Efi->Attributes = Attributes;

  Status = DynHiiAddVarstoreName (Name, &Efi->Name);
  if (EFI_ERROR (Status)) {
    FreePool (Varstore);
    return Status;
  }

  InsertTailList (&Formset->VarstoreList, &Varstore->Hdr.Link);

  return EFI_SUCCESS;
}

/** Add an name-value type Variable Store (Varstore) under a Formset.

  Add the name-value variable store under a formset.

  @param [in]  FormsetHandle      Formset handle under which Varstore is to be
                                  added.
  @param [in]  Guid               Varstore GUID.
  @param [in]  VarstoreId         Varstore ID.

  @retval  EFI_SUCCESS            The varstore was created successfully.
  @retval  EFI_UNSUPPORTED        Adding Varstore of the given type is currently
                                  not supported.
  @retval  EFI_INVALID_PARAMETER  The VarstoreType, or any other input parameter
                                  is invalid.
  @retval  EFI_OUT_OF_RESOURCES   Unable to allocate memory.

**/
EFI_STATUS
EFIAPI
DynHiiAddVarstoreNameValue (
  IN            DYN_HII_HANDLE   FormsetHandle,
  IN  CONST     EFI_GUID         *Guid,
  IN            EFI_VARSTORE_ID  VarstoreId
  )
{
  EFI_STATUS        Status;
  DYN_HII_FORMSET   *Formset;
  DYN_HII_VARSTORE  *Varstore;

  Formset = FormsetHandle;
  if ((Formset == NULL) || (Formset->Hdr.Type != DynHiiNodeFormset)) {
    return EFI_INVALID_PARAMETER;
  }

  if (Formset->Hdr.FormsetHandle == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if ((Guid == NULL) || (VarstoreId == 0)) {
    return EFI_INVALID_PARAMETER;
  }

  Status = DynHiiVarstoreIdCheck (&Formset->VarstoreList, VarstoreId);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Varstore = AllocateZeroPool (sizeof (*Varstore));
  if (Varstore == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  Varstore->Hdr.Type          = DynHiiNodeVarstore;
  Varstore->Hdr.Scope         = FALSE;
  Varstore->Hdr.FormsetHandle = Formset->Hdr.FormsetHandle;
  InitializeListHead (&Varstore->Hdr.Link);

  Varstore->VarstoreType = DynHiiVarstoreNameValue;

  CopyGuid (&Varstore->Data.NameValue.Guid, Guid);
  Varstore->Data.NameValue.VarstoreId = VarstoreId;

  InsertTailList (&Formset->VarstoreList, &Varstore->Hdr.Link);

  return EFI_SUCCESS;
}

/** Free up all the memory used by a Formset hierarchy.

  Free up all the memory that had been allocated for the Formset and it's
  child nodes, including Varstores, Forms, individual Statements etc.

  @param [in]  FormsetHandle    Handle to the formset hierarchy that needs to be
                                freed up.

**/
VOID
EFIAPI
DynHiiFreeFormSet (
  IN DYN_HII_HANDLE  FormsetHandle
  )
{
  DYN_HII_FORMSET  *Formset;

  Formset = FormsetHandle;
  if ((Formset == NULL) || ((Formset->Hdr.Type != DynHiiNodeFormset))) {
    return;
  }

  DynHiiFreeVarstoreList (&Formset->VarstoreList);
  DynHiiFreeDefaultStoreList (&Formset->DefaultstoreList);
  DynHiiFreeFormsetChildren (&Formset->ChildList);
  DynHiiFreeQuestionIdBuf (&Formset->QuestionIdArr);

  FreePool (Formset);
}
